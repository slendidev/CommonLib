module;

#include <cmath>

export module CommonLib:Math;

import :Types;
import :TypeTraits;

export namespace CL::Math {

template<typename F>
inline constexpr F PiV = F(3.141592653589793238462643383279502884L);

template<typename F> inline constexpr F TauV = F(2) * PiV<F>;

template<typename F>
inline constexpr F Ln2V = F(0.693147180559945309417232121458176568L);

template<typename F>
inline constexpr F EV = F(2.718281828459045235360287471352662498L);

// Basic math

using std::abs;
using std::floor;
using std::llround;
using std::lround;
using std::nearbyint;
using std::rint;
using std::round;
using std::trunc;

// Roots

using std::cbrt;
using std::hypot;
using std::sqrt;

// Trigonometry

using std::acos;
using std::asin;
using std::atan;
using std::atan2;
using std::cos;
using std::sin;
using std::tan;

// Hyperbolic functions

using std::acosh;
using std::asinh;
using std::atanh;
using std::cosh;
using std::sinh;
using std::tanh;

// Exponential and logarithmic functions

using std::exp;
using std::exp2;
using std::expm1;
using std::log;
using std::log10;
using std::log1p;
using std::log2;

// Floating-point operations

using std::copysign;
using std::fdim;
using std::fma;
using std::fmax;
using std::fmin;
using std::fmod;
using std::nextafter;
using std::nexttoward;
using std::remainder;
using std::remquo;

// Floating-point decomposition

using std::frexp;
using std::ilogb;
using std::ldexp;
using std::logb;
using std::modf;
using std::scalbln;
using std::scalbn;

// Floating-point classification

using std::fpclassify;
using std::isfinite;
using std::isinf;
using std::isnan;
using std::isnormal;
using std::signbit;

template<typename T>
requires IsIntegralV<T> constexpr auto ceil(T x) noexcept -> T
{
	return x;
}

template<typename F>
requires IsFloatingPointV<F> constexpr F ceil(F x) noexcept
{
	return std::ceil(x);
}

template<typename T>
requires IsIntegralV<T> constexpr T div_ceil(T x, T y) noexcept
{
	if constexpr (IsUnsignedIntegralV<T>) {
		return x / y + (x % y != 0);
	} else {
		bool q_pos = (x >= 0) == (y >= 0);
		return x / y + (x % y != 0 && q_pos);
	}
}

template<typename T> constexpr T min(T a, T b) noexcept
{
	return b < a ? b : a;
}

template<typename T> constexpr T max(T a, T b) noexcept
{
	return a < b ? b : a;
}

template<typename T> constexpr T clamp(T x, T lo, T hi) noexcept
{
	return min(max(x, lo), hi);
}

template<typename T> constexpr auto median3(T a, T b, T c) -> T
{
	if (a > b) {
		auto t { a };
		a = b;
		b = t;
	}
	if (b > c) {
		auto t { b };
		b = c;
		c = t;
	}
	if (a > b) {
		auto t { a };
		a = b;
		b = t;
	}
	return b;
}

template<typename T, typename I>
requires IsIntegralV<I> constexpr T pow(T x, I n) noexcept
{
	if constexpr (!IsUnsignedIntegralV<I>) {
		if (n < I(0))
			x = T(1) / x;
	}

	T r = T(1);

	while (n != I(0)) {
		if (n % I(2) != I(0))
			r *= x;

		n /= I(2);

		if (n != I(0))
			x *= x;
	}

	return r;
}

template<typename F>
requires IsFloatingPointV<F> constexpr F pow(F x, F y) noexcept
{
	return std::pow(x, y);
}

}
