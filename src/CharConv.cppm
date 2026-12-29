module;

#include <cfloat>
#include <cmath>
#include <new>

export module CommonLib:CharConv;

import :Result;
import :StringView;
import :TypeTraits;
import :Types;

export namespace CL {
enum class CharConvError {
	InvalidBase,
	InvalidInput,
	Overflow,
	BufferTooSmall,
	InvalidPrecision
};

enum class FloatNotation { Shortest, Fixed, Scientific };

template<typename T>
concept CharConvInteger = IsIntegralV<T> && !IsSameV<T, bool>;

template<typename T> struct ParsedNumber {
	T value;
	usize consumed;
};

template<CharConvInteger T>
constexpr auto to_chars(char *output, usize capacity, T value,
    unsigned base = 10, bool uppercase = false) -> Result<usize, CharConvError>
{
	using R = Result<usize, CharConvError>;
	if (base < 2 || base > 36)
		return R::Err(CharConvError::InvalidBase);

	bool negative { false };
	if constexpr (IsSignedIntegralV<T>)
		negative = value < 0;
	using U = unsigned long long;
	static_assert(sizeof(T) <= sizeof(U));

	U magnitude { static_cast<U>(value) };
	if (negative)
		magnitude = U(0) - magnitude;

	char reversed[sizeof(U) * 8 + 1];
	usize count { 0 };
	do {
		unsigned digit { static_cast<unsigned>(magnitude % base) };
		reversed[count++] = static_cast<char>(
		    digit < 10 ? '0' + digit : (uppercase ? 'A' : 'a') + digit - 10);
		magnitude /= base;
	} while (magnitude);

	if (negative)
		reversed[count++] = '-';
	if (count > capacity)
		return R::Err(CharConvError::BufferTooSmall);

	for (usize i { 0 }; i < count; ++i)
		output[i] = reversed[count - i - 1];
	return R::Ok(count);
}

/// Parse an integer prefix and report how many bytes it consumed.
template<CharConvInteger T>
constexpr auto from_chars_partial(StringView input, unsigned base = 10)
    -> Result<ParsedNumber<T>, CharConvError>
{
	using R = Result<ParsedNumber<T>, CharConvError>;
	using U = unsigned long long;
	static_assert(sizeof(T) <= sizeof(U));
	if (base < 2 || base > 36)
		return R::Err(CharConvError::InvalidBase);

	usize pos { 0 };

	bool negative { false };
	if constexpr (IsSignedIntegralV<T>) {
		negative = input.size() && input.data()[0] == '-';
		if (negative)
			++pos;
	}

	constexpr unsigned bits { sizeof(T) * 8 };
	constexpr U max_unsigned { ~U(0) >> (sizeof(U) * 8 - bits) };
	U limit { max_unsigned };
	if constexpr (IsSignedIntegralV<T>)
		limit = (max_unsigned >> 1) + static_cast<U>(negative);

	usize start { pos };
	U value { 0 };
	while (pos < input.size()) {
		char c { input.data()[pos] };
		unsigned digit { c >= '0' && c <= '9' ? static_cast<unsigned>(c - '0')
			    : c >= 'a' && c <= 'z' ? static_cast<unsigned>(c - 'a' + 10)
			    : c >= 'A' && c <= 'Z' ? static_cast<unsigned>(c - 'A' + 10)
			                           : 36 };
		if (digit >= base)
			break;
		if (digit > limit || value > (limit - digit) / base)
			return R::Err(CharConvError::Overflow);
		value = value * base + digit;
		++pos;
	}

	if (pos == start)
		return R::Err(CharConvError::InvalidInput);
	return R::Ok({ static_cast<T>(negative ? U(0) - value : value), pos });
}

/// Parse an integer prefix and return its value.
template<CharConvInteger T>
constexpr auto from_chars(StringView input, unsigned base = 10)
    -> Result<T, CharConvError>
{
	return from_chars_partial<T>(input, base)
	    .map([](ParsedNumber<T> const &parsed) { return parsed.value; });
}

}

namespace CL::CharConvDetail {
constexpr int DecimalCapacity { -LDBL_MIN_EXP + LDBL_MANT_DIG + LDBL_MAX_EXP
	+ 32 };
struct Decimal {
	unsigned char digits[DecimalCapacity] { };
	int size { 1 };
	int scale { 0 };

	void multiply(unsigned factor, unsigned carry = 0)
	{
		for (int i { 0 }; i < size; ++i) {
			unsigned v { digits[i] * factor + carry };
			digits[i] = static_cast<unsigned char>(v % 10);
			carry = v / 10;
		}
		while (carry) {
			digits[size++] = static_cast<unsigned char>(carry % 10);
			carry /= 10;
		}
	}

	void decrement()
	{
		int i { 0 };
		while (!digits[i])
			digits[i++] = 9;
		--digits[i];
		while (size > 1 && !digits[size - 1])
			--size;
	}

	void binary_scale(int exponent)
	{
		// Batch powers to avoid traversing the digits once per binary bit.
		if (exponent >= 0) {
			while (exponent >= 16) {
				multiply(65536);
				exponent -= 16;
			}
			multiply(1u << exponent);
		} else {
			scale = -exponent;
			while (exponent <= -8) {
				multiply(390625); // 5^8
				exponent += 8;
			}
			while (exponent++)
				multiply(5);
		}
	}

	int exponent() const { return size - scale - 1; }

	unsigned at(int power) const
	{
		int i { power + scale };
		return i >= 0 && i < size ? digits[i] : 0;
	}

	void round(int power, int direction = 0)
	{
		int cut { power + scale };
		if (cut <= 0)
			return;
		unsigned first { at(power - 1) };
		bool tail { false };
		for (int i { 0 }; i < cut - 1 && i < size; ++i)
			tail |= digits[i] != 0;
		bool up { direction > 0 ? first || tail
			                    : direction == 0
			        && (first > 5
			            || (first == 5 && (tail || (at(power) & 1)))) };
		int remaining { cut < size ? size - cut : 0 };
		for (int i { 0 }; i < remaining; ++i)
			digits[i] = digits[i + cut];
		size = remaining ? remaining : 1;
		if (!remaining)
			digits[0] = 0;
		scale = -power;
		if (up)
			multiply(1, 1);
	}

	bool zero() const { return size == 1 && digits[0] == 0; }

	void trim()
	{
		if (zero()) {
			scale = 0;
			return;
		}
		int n { 0 };
		while (n < size - 1 && !digits[n])
			++n;
		for (int i { n }; i < size; ++i)
			digits[i - n] = digits[i];
		size -= n;
		scale -= n;
	}
};

inline int compare(Decimal const &a, Decimal const &b)
{
	if (a.zero())
		return b.zero() ? 0 : -1;
	if (b.zero())
		return 1;
	if (a.exponent() != b.exponent())
		return a.exponent() < b.exponent() ? -1 : 1;
	int end { a.scale > b.scale ? -a.scale : -b.scale };
	for (int p { a.exponent() }; p >= end; --p)
		if (a.at(p) != b.at(p))
			return a.at(p) < b.at(p) ? -1 : 1;
	return 0;
}

template<typename T>
Decimal shortest(T value, Decimal &exact, bool find_shortest)
{
	constexpr int bits { IsSameV<T, float> ? FLT_MANT_DIG
		    : IsSameV<T, double>           ? DBL_MANT_DIG
		                                   : LDBL_MANT_DIG };
	constexpr int min_exp { IsSameV<T, float> ? FLT_MIN_EXP
		    : IsSameV<T, double>              ? DBL_MIN_EXP
		                                      : LDBL_MIN_EXP };
	int exponent;
	T fraction { std::frexp(value, &exponent) };
	bool asymmetric { fraction == T(0.5) && exponent > min_exp };
	int count { bits };
	if (exponent < min_exp)
		count -= min_exp - exponent;

	Decimal mantissa;
	for (int i { 0 }; i < count; ++i) {
		fraction *= T(2);
		unsigned bit { fraction >= T(1) };
		fraction -= static_cast<T>(bit);
		mantissa.multiply(2, bit);
	}

	int shift { exponent - count };
	bool inclusive { !(mantissa.digits[0] & 1) };
	exact = mantissa;
	exact.binary_scale(shift);
	if (!find_shortest)
		return exact;

	Decimal lower { mantissa };
	Decimal upper { mantissa };
	lower.multiply(asymmetric ? 4 : 2);
	lower.decrement();
	lower.binary_scale(shift - (asymmetric ? 2 : 1));
	upper.multiply(2, 1);
	upper.binary_scale(shift - 1);

	for (int n { 1 }; n <= bits; ++n) {
		constexpr int directions[] { 0, -1, 1 };
		for (int direction : directions) {
			Decimal candidate { exact };
			candidate.round(exact.exponent() - n + 1, direction);
			int lo { compare(candidate, lower) };
			int hi { compare(candidate, upper) };
			if ((lo > 0 || (inclusive && lo == 0))
			    && (hi < 0 || (inclusive && hi == 0))) {
				candidate.trim();
				return candidate;
			}
		}
	}
	return exact;
}

template<typename Put>
void render_decimal(
    Decimal const &d, FloatNotation notation, int precision, Put put)
{
	auto digit { [&](unsigned value) { put(static_cast<char>('0' + value)); } };
	int exp { d.exponent() };
	int fractional { d.scale > 0 ? d.scale : 0 };
	int scientific_fraction { d.size - 1 };
	int abs_exp { exp < 0 ? -exp : exp };
	int exponent_digits { 2 };
	for (int x { abs_exp }; x >= 100; x /= 10)
		++exponent_digits;
	int fixed_length { (exp >= 0 ? exp + 1 : 1)
		+ (fractional ? fractional + 1 : 0) };
	int scientific_length { 1
		+ (scientific_fraction ? scientific_fraction + 1 : 0) + 2
		+ exponent_digits };
	bool scientific { notation == FloatNotation::Scientific
		|| (notation == FloatNotation::Shortest
		    && (precision < 0
		            ? scientific_length < fixed_length
		            : exp < -4 || exp >= (precision ? precision : 1))) };

	if (scientific) {
		if (notation == FloatNotation::Scientific && precision >= 0)
			scientific_fraction = precision;
		digit(d.at(exp));
		if (scientific_fraction)
			put('.');
		for (int i { 1 }; i <= scientific_fraction; ++i)
			digit(d.at(exp - i));
		put('e');
		put(exp < 0 ? '-' : '+');
		int divisor { 1 };
		for (int i { 1 }; i < exponent_digits; ++i)
			divisor *= 10;
		while (divisor) {
			digit(static_cast<unsigned>(abs_exp / divisor % 10));
			divisor /= 10;
		}
	} else {
		if (notation == FloatNotation::Fixed && precision >= 0)
			fractional = precision;
		for (int p { exp > 0 ? exp : 0 }; p >= 0; --p)
			digit(d.at(p));
		if (fractional)
			put('.');
		for (int p { -1 }; p >= -fractional; --p)
			digit(d.at(p));
	}
}

}

export namespace CL {
template<typename T>
requires IsFloatingPointV<T> auto to_chars(char *output, usize capacity,
    T value, FloatNotation notation = FloatNotation::Shortest,
    int precision = -1) -> Result<usize, CharConvError>
{
	using R = Result<usize, CharConvError>;
	using namespace CharConvDetail;
	static_assert(FLT_RADIX == 2);

	if (precision < -1)
		return R::Err(CharConvError::InvalidPrecision);
	if (precision > DecimalCapacity)
		return R::Err(CharConvError::InvalidPrecision);

	usize pos { 0 };

	auto put { [&](char c) {
		if (pos < capacity)
			output[pos] = c;

		++pos;
	} };
	if (std::signbit(value)) {
		put('-');
		value = -value;
	}

	if (!std::isfinite(value)) {
		char const *word { std::isnan(value) ? "nan" : "inf" };
		while (*word)
			put(*word++);
	} else {
		Decimal exact, d;
		if (value != T(0))
			d = shortest(value, exact, precision < 0);
		if (precision >= 0) {
			d = exact;
			int power { notation == FloatNotation::Fixed ? -precision
				                                         : d.exponent()
				        - (notation == FloatNotation::Scientific
				                ? precision
				                : (precision ? precision - 1 : 0)) };
			d.round(power);
			d.trim();
		}
		render_decimal(d, notation, precision, put);
	}

	return pos > capacity ? R::Err(CharConvError::BufferTooSmall) : R::Ok(pos);
}
}
