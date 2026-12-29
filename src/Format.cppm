module;

#include <cfloat>

export module CommonLib:Format;

import :CharConv;
import :Errors;
import :FixedString;
import :FixedStringWriter;
import :Result;
import :Span;
#if COMMONLIB_ENABLE_HOSTED
import :Stdio;
#endif
import :String;
import :StringView;
import :StringWriter;
import :TypeTraits;
import :Types;
import :Writer;

export {
	namespace CL {

	using FormatError = Errors;
	using FormatResult = Result<void, FormatError>;

	namespace detail {

	inline constexpr auto digit(char c) -> bool { return c >= '0' && c <= '9'; }

	inline constexpr auto number(StringView text, usize &pos, usize &value)
	    -> bool
	{
		value = 0;

		while (pos < text.size() && digit(text.data()[pos])) {
			usize n { static_cast<usize>(text.data()[pos++] - '0') };
			if (value > (static_cast<usize>(-1) - n) / 10)
				return false;
			value = value * 10 + n;
		}

		return true;
	}

	template<typename W> struct BasicFormatter {
		constexpr explicit BasicFormatter(W &writer)
		    : m_writer { writer }
		{
		}

		constexpr auto writer() -> W & { return m_writer; }

		constexpr auto emit(StringView text) -> FormatResult
		{
			if constexpr (IsSameV<W, WriterRef>) {
				return m_writer.emit(text.data(), text.size());
			} else {
				auto result { m_writer.write(
					Span<char const> { text.data(), text.size() }) };
				if (result.is_err())
					return FormatResult::Err(result.unwrap_err());

				return FormatResult::Ok();
			}
		}

		static constexpr auto invalid() -> FormatResult
		{
			return FormatResult::Err(ErrorsV::InvalidFormat { });
		}

		static constexpr auto unsupported() -> FormatResult
		{
			return FormatResult::Err(ErrorsV::UnsupportedFormat { });
		}

		constexpr auto repeat(char ch, usize count) -> FormatResult
		{
			for (usize i { }; i < count; ++i) {
				auto result { emit(StringView(&ch, 1)) };
				if (result.is_err())
					return result;
			}

			return FormatResult::Ok();
		}

		struct Alignment {
			char fill { ' ' };
			char align { };
			usize width { };
		};

		static constexpr auto parse_alignment(
		    StringView raw, usize &i, Alignment &options) -> void
		{
			auto is_align { [](char c) {
				return c == '<' || c == '>' || c == '^';
			} };

			if (i < raw.size() && raw.size() - i > 1
			    && is_align(raw.data()[i + 1])) {
				options.fill = raw.data()[i++];
				options.align = raw.data()[i++];
			} else if (i < raw.size() && is_align(raw.data()[i]))
				options.align = raw.data()[i++];
		}

		static constexpr auto parse_width(
		    StringView raw, usize &i, Alignment &options) -> bool
		{
			return detail::number(raw, i, options.width);
		}

		constexpr auto field(usize size, Alignment const &options,
		    char default_align, auto write) -> FormatResult
		{
			usize extra { options.width > size ? options.width - size : 0 };
			char align { options.align ? options.align : default_align };
			usize left { align == '>' ? extra
				                      : (align == '^' ? extra / 2 : 0) };

			auto result { repeat(options.fill, left) };
			if (result.is_err())
				return result;

			result = write();
			if (result.is_err())
				return result;

			return repeat(options.fill, extra - left);
		}

		constexpr auto field(StringView text, Alignment const &options,
		    char default_align = '<') -> FormatResult
		{
			return field(text.size(), options, default_align,
			    [&] { return emit(text); });
		}

	private:
		W &m_writer;
	};

	}

	using Formatter = detail::BasicFormatter<WriterRef>;

	namespace detail {

	inline constexpr int MaxFormatPrecision { 300 };

	template<typename F> struct NumberOptions {
		typename F::Alignment alignment;
		char presentation { };
		bool alternate { };
		bool sign_plus { };
		bool zero_pad { };
		usize precision { };
		bool has_precision { };
	};

	template<typename F>
	constexpr auto parse_number_options(StringView text, NumberOptions<F> &spec)
	    -> bool
	{
		usize i { };
		F::parse_alignment(text, i, spec.alignment);
		if (i < text.size() && text.data()[i] == '+') {
			spec.sign_plus = true;
			++i;
		}

		if (i < text.size() && text.data()[i] == '#') {
			spec.alternate = true;
			++i;
		}

		if (i < text.size() && text.data()[i] == '0') {
			spec.zero_pad = true;
			++i;
		}

		if (!F::parse_width(text, i, spec.alignment))
			return false;

		if (i < text.size() && text.data()[i] == '.') {
			++i;
			spec.has_precision = true;
			if (i == text.size() || !digit(text.data()[i])
			    || !number(text, i, spec.precision))
				return false;
		}

		if (i < text.size())
			spec.presentation = text.data()[i++];

		return i == text.size();
	}

	template<typename T>
	constexpr auto convert_number(char *data, usize capacity, T value,
	    auto const &spec) -> Result<usize, CharConvError>
	{
		using Conversion = Result<usize, CharConvError>;

		if constexpr (IsIntegralV<T>) {
			if (spec.has_precision)
				return Conversion::Err(CharConvError::InvalidPrecision);

			switch (spec.presentation) {
			case 'x':
			case 'X':
				return CL::to_chars(
				    data, capacity, value, 16, spec.presentation == 'X');
			case 'b':
				return CL::to_chars(data, capacity, value, 2);
			case 'o':
				return CL::to_chars(data, capacity, value, 8);
			case 0:
				if (!spec.alternate)
					return CL::to_chars(data, capacity, value);
				break;
			}

			return Conversion::Err(CharConvError::InvalidInput);
		} else {
			bool scientific { spec.presentation == 'e'
				|| spec.presentation == 'E' };
			if (spec.alternate || (spec.presentation && !scientific))
				return Conversion::Err(CharConvError::InvalidInput);
			if (spec.has_precision && spec.precision > MaxFormatPrecision)
				return Conversion::Err(CharConvError::InvalidPrecision);

			auto notation { scientific   ? FloatNotation::Scientific
				    : spec.has_precision ? FloatNotation::Fixed
				                         : FloatNotation::Shortest };
			int precision {
				spec.has_precision ? static_cast<int>(spec.precision) : -1
			};

			return CL::to_chars(data, capacity, value, notation, precision);
		}
	}

	template<typename T>
	constexpr auto number_format(
	    T value, auto &formatter, StringView raw, bool debug) -> FormatResult
	{
		NumberOptions<RemoveConstRef<decltype(formatter)>> spec;
		if (!parse_number_options(raw, spec) || (debug && spec.presentation))
			return formatter.invalid();

		constexpr usize capacity { IsIntegralV<T>
			    ? sizeof(T) * 8 + 1
			    : (IsSameV<T, float>           ? FLT_MAX_10_EXP
			              : IsSameV<T, double> ? DBL_MAX_10_EXP
			                                   : LDBL_MAX_10_EXP)
			        + MaxFormatPrecision + 3 };
		char data[capacity];
		auto converted { convert_number(data, sizeof(data), value, spec) };
		if (converted.is_err())
			return formatter.unsupported();

		usize size { converted.unwrap() };
		bool negative { size != 0 && data[0] == '-' };
		StringView digits(data + negative, size - negative);

		if (spec.presentation == 'E') {
			for (usize i { 0 }; i < size; ++i) {
				if (data[i] >= 'a' && data[i] <= 'z')
					data[i] = static_cast<char>(data[i] - 'a' + 'A');
			}
		}

		char prefix[3];
		usize prefix_size { 0 };
		if (negative || spec.sign_plus)
			prefix[prefix_size++] = negative ? '-' : '+';

		if (spec.alternate) {
			prefix[prefix_size++] = '0';
			prefix[prefix_size++]
			    = spec.presentation == 'X' ? 'x' : spec.presentation;
		}

		usize field_size { prefix_size + digits.size() };
		usize zeros { spec.zero_pad && spec.alignment.width > field_size
			    ? spec.alignment.width - field_size
			    : 0 };

		return formatter.field(field_size + zeros, spec.alignment, '>', [&] {
			if (prefix_size) {
				auto result { formatter.emit(StringView(prefix, prefix_size)) };
				if (result.is_err())
					return result;
			}

			if (zeros) {
				auto result { formatter.repeat('0', zeros) };
				if (result.is_err())
					return result;
			}

			return formatter.emit(digits);
		});
	}

	}

	inline constexpr auto format_display(
	    char const *value, auto &formatter, StringView spec) -> FormatResult
	{
		if (!value)
			return formatter.unsupported();

		return format_display(StringView(value), formatter, spec);
	}

	inline constexpr auto format_debug(
	    char const *value, auto &formatter, StringView spec) -> FormatResult
	{
		if (!value)
			return formatter.unsupported();

		return format_debug(StringView(value), formatter, spec);
	}

	inline constexpr auto format_display(
	    char value, auto &formatter, StringView spec) -> FormatResult
	{
		return format_display(StringView(&value, 1), formatter, spec);
	}

	inline constexpr auto format_debug(
	    char value, auto &formatter, StringView spec) -> FormatResult
	{
		return detail::quote_text(formatter, StringView(&value, 1), '\'', spec);
	}

	template<typename T>
	requires IsSameV<T, bool>
	constexpr auto format_display(T value, auto &formatter, StringView spec)
	    -> FormatResult
	{
		return format_display(
		    StringView(value ? "true" : "false"), formatter, spec);
	}

	template<typename T>
	requires IsSameV<T, bool>
	constexpr auto format_debug(T value, auto &formatter, StringView spec)
	    -> FormatResult
	{
		return format_display(value, formatter, spec);
	}

	template<typename T>
	concept FormattableNumber = (IsIntegralV<T> || IsFloatingPointV<T>)
	    && !IsSameV<T, char> && !IsSameV<T, bool>;

	template<FormattableNumber T>
	constexpr auto format_display(T value, auto &formatter, StringView spec)
	    -> FormatResult
	{
		return detail::number_format(value, formatter, spec, false);
	}

	template<FormattableNumber T>
	constexpr auto format_debug(T value, auto &formatter, StringView spec)
	    -> FormatResult
	{
		return detail::number_format(value, formatter, spec, true);
	}

	template<typename T> struct NamedFormatArgument {
		StringView name;
		T const &value;
	};

	template<typename T>
	constexpr auto arg(StringView name, T const &value)
	    -> NamedFormatArgument<T>
	{
		return { name, value };
	}

	namespace detail {

	template<typename T>
	constexpr auto format_value(auto &formatter, T const &value, StringView raw)
	    -> FormatResult
	{
		bool debug { raw.size() && raw.data()[raw.size() - 1] == '?' };
		if (debug)
			raw = StringView(raw.data(), raw.size() - 1);

		if (debug) {
			if constexpr (requires { format_debug(value, formatter, raw); })
				return format_debug(value, formatter, raw);
		} else {
			if constexpr (requires { format_display(value, formatter, raw); })
				return format_display(value, formatter, raw);
		}

		return FormatResult::Err(ErrorsV::UnsupportedFormat { });
	}

	enum class ArgumentIndexing { Unset, Automatic, Manual };

	struct ReplacementField {
		StringView name;
		StringView spec;
		usize index { };
	};

	inline constexpr auto identifier_start(char c) -> bool
	{
		return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
	}

	inline constexpr auto parse_field(StringView pattern, usize &pos,
	    ArgumentIndexing &indexing, usize &next, ReplacementField &field)
	    -> bool
	{
		if (pos == pattern.size())
			return false;

		char first { pattern.data()[pos] };
		if (digit(first)) {
			if (indexing == ArgumentIndexing::Automatic
			    || !number(pattern, pos, field.index))
				return false;

			indexing = ArgumentIndexing::Manual;
		} else if (identifier_start(first)) {
			usize start { pos++ };
			while (pos < pattern.size()) {
				char c { pattern.data()[pos] };
				if (!identifier_start(c) && !digit(c))
					break;

				++pos;
			}

			field.name = StringView { pattern.data() + start, pos - start };
		} else if (first == ':' || first == '}') {
			if (indexing == ArgumentIndexing::Manual)
				return false;

			indexing = ArgumentIndexing::Automatic;
			field.index = next++;
		} else
			return false;

		if (pos < pattern.size() && pattern.data()[pos] == ':') {
			usize start { ++pos };
			usize depth { };
			while (pos < pattern.size()) {
				char c { pattern.data()[pos] };
				if (c == '}') {
					if (depth == 0)
						break;

					--depth;
				} else if (c == '{')
					++depth;

				++pos;
			}

			field.spec = StringView { pattern.data() + start, pos - start };
		}

		return pos < pattern.size() && pattern.data()[pos++] == '}';
	}

	template<typename T>
	constexpr auto argument_value(T const &value) -> T const &
	{
		return value;
	}

	template<typename T>
	constexpr auto argument_value(NamedFormatArgument<T> const &arg)
	    -> T const &
	{
		return arg.value;
	}

	template<typename T>
	constexpr auto argument_has_name(T const &, StringView) -> bool
	{
		return false;
	}

	template<typename T>
	constexpr auto argument_has_name(
	    NamedFormatArgument<T> const &arg, StringView name) -> bool
	{
		return arg.name == name;
	}

	template<typename... Args>
	constexpr auto select_argument(auto &formatter,
	    ReplacementField const &field, Args const &...args) -> FormatResult
	{
		FormatResult result { FormatResult::Err(
			ErrorsV::MissingFormatArgument { }) };
		usize current { };

		auto try_argument { [&](auto const &arg) {
			bool matches { field.name.is_empty()
				    ? current++ == field.index
				    : argument_has_name(arg, field.name) };
			if (!matches)
				return false;

			result = format_value(formatter, argument_value(arg), field.spec);
			return true;
		} };
		(void)(try_argument(args) || ...);

		return result;
	}

	template<typename... Args>
	constexpr auto format_into(auto &formatter, StringView pattern,
	    Args const &...args) -> FormatResult
	{
		detail::ArgumentIndexing indexing { };
		usize next { };

		for (usize i { }; i < pattern.size();) {
			char c { pattern.data()[i++] };

			if (c == '{' || c == '}') {
				if (i < pattern.size() && pattern.data()[i] == c) {
					++i;
					auto result { formatter.emit(StringView(&c, 1)) };
					if (result.is_err())
						return result;
					continue;
				}

				if (c == '}')
					return FormatResult::Err(ErrorsV::InvalidFormat { });

				detail::ReplacementField field;
				if (!detail::parse_field(pattern, i, indexing, next, field))
					return FormatResult::Err(ErrorsV::InvalidFormat { });

				auto result { detail::select_argument(
					formatter, field, args...) };
				if (result.is_err())
					return result;
			} else {
				auto start { i - 1 };
				while (i < pattern.size() && pattern.data()[i] != '{'
				    && pattern.data()[i] != '}')
					++i;
				auto result { formatter.emit(
					StringView(pattern.data() + start, i - start)) };
				if (result.is_err())
					return result;
			}
		}
		return FormatResult::Ok();
	}

	}

	template<Writer W, typename... Args>
	auto format_to(W &destination, StringView pattern, Args const &...args)
	    -> FormatResult
	{
		WriterRef writer { destination };
		Formatter formatter { writer };
		return detail::format_into(formatter, pattern, args...);
	}

	template<usize Capacity, typename... Args>
	constexpr auto format_to(FixedStringWriter<Capacity> &destination,
	    StringView pattern, Args const &...args) -> FormatResult
	{
		if consteval {
			detail::BasicFormatter formatter { destination };
			return detail::format_into(formatter, pattern, args...);
		} else {
			WriterRef writer { destination };
			Formatter formatter { writer };
			return detail::format_into(formatter, pattern, args...);
		}
	}

#if COMMONLIB_ENABLE_HOSTED
	template<typename... Args>
	requires(sizeof...(Args) > 0)
	auto print(StringView pattern, Args const &...args) -> void
	{
		auto output { standard_output().lock() };
		auto result { format_to(output, pattern, args...) };
		if (result.is_err())
			panic_error(result.unwrap_err());
	}

	template<typename T> auto print(T const &value) -> void
	{
		print("{}", value);
	}

	template<typename... Args>
	requires(sizeof...(Args) > 0)
	auto println(StringView pattern, Args const &...args) -> void
	{
		auto output { standard_output().lock() };
		WriterRef writer { output };
		Formatter formatter { writer };
		auto result { detail::format_into(formatter, pattern, args...) };
		if (result.is_err())
			panic_error(result.unwrap_err());

		auto newline { formatter.emit("\n") };
		if (newline.is_err())
			panic_error(newline.unwrap_err());
	}

	template<typename T> auto println(T const &value) -> void
	{
		println("{}", value);
	}

	inline auto println() -> void { print('\n'); }

	template<typename... Args>
	requires(sizeof...(Args) > 0)
	auto eprint(StringView pattern, Args const &...args) -> void
	{
		auto output { standard_error().lock() };
		auto result { format_to(output, pattern, args...) };
		if (result.is_err())
			panic_error(result.unwrap_err());
	}

	template<typename T> auto eprint(T const &value) -> void
	{
		eprint("{}", value);
	}

	template<typename... Args>
	requires(sizeof...(Args) > 0)
	auto eprintln(StringView pattern, Args const &...args) -> void
	{
		auto output { standard_error().lock() };
		WriterRef writer { output };
		Formatter formatter { writer };
		auto result { detail::format_into(formatter, pattern, args...) };
		if (result.is_err())
			panic_error(result.unwrap_err());

		auto newline { formatter.emit("\n") };
		if (newline.is_err())
			panic_error(newline.unwrap_err());
	}

	template<typename T> auto eprintln(T const &value) -> void
	{
		eprintln("{}", value);
	}

	inline auto eprintln() -> void { eprint('\n'); }
#endif

	template<usize Capacity, typename... Args>
	constexpr auto format_fixed(StringView pattern, Args const &...args)
	    -> FixedString<Capacity>
	{
		FixedStringWriter<Capacity> writer;
		auto result { format_to(writer, pattern, args...) };
		if (result.is_err())
			panic_error(result.unwrap_err());

		return writer.to_string();
	}

	template<typename... Args>
	constexpr auto try_format(StringView pattern, Args const &...args)
	    -> Result<String, FormatError>
	{
		StringWriter writer;
		auto result { [&] {
			if consteval {
				detail::BasicFormatter formatter { writer };
				return detail::format_into(formatter, pattern, args...);
			} else {
				return format_to(writer, pattern, args...);
			}
		}() };

		if (result.is_err())
			return Result<String, FormatError>::Err(result.unwrap_err());

		auto string { writer.to_string() };
		if (string.is_err())
			return Result<String, FormatError>::Err(string.unwrap_err());

		return Result<String, FormatError>::Ok(
		    static_cast<String &&>(string.unwrap()));
	}

	template<typename... Args>
	constexpr auto format(StringView pattern, Args const &...args) -> String
	{
		auto result { try_format(pattern, args...) };
		if (result.is_err())
			panic_error(result.unwrap_err());

		return static_cast<String &&>(result.unwrap());
	}
	}
}
