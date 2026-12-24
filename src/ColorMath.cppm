export module CommonLib:ColorMath;

import :Array;
import :Math;
import :Types;
import :TypeTraits;

namespace CL::ColorMath {

// HSV/HSL utilities

template<typename F>
requires IsFloatingPointV<F>
[[nodiscard]] constexpr auto rgb_hue(F r, F g, F b, F max, F delta) noexcept
    -> F
{
	if (delta == F(0))
		return F(0);

	F h;

	if (max == r)
		h = (g - b) / delta;
	else if (max == g)
		h = (b - r) / delta + F(2);
	else
		h = (r - g) / delta + F(4);

	return Math::wrap_turns(h / F(6));
}

template<typename F>
requires IsFloatingPointV<F>
[[nodiscard]] constexpr auto hue_to_rgb(F h, F c) noexcept -> Array<F, 3>
{
	h = Math::wrap_turns(h) * F(6);

	auto const i = static_cast<u32>(h);
	F const f = h - static_cast<F>(i);

	F const x = c * ((i & 1u) ? F(1) - f : f);

	switch (i) {
	case 0:
		return { c, x, F(0) };
	case 1:
		return { x, c, F(0) };
	case 2:
		return { F(0), c, x };
	case 3:
		return { F(0), x, c };
	case 4:
		return { x, F(0), c };
	default:
		return { c, F(0), x };
	}
}

// sRGB transfer functions

template<typename F>
requires IsFloatingPointV<F>
[[nodiscard]] constexpr auto srgb_to_linear(F x) -> F
{
	return x <= F(0.04045L) ? x / F(12.92L)
	                        : Math::pow((x + F(0.055L)) / F(1.055L), F(2.4L));
}

template<typename F>
requires IsFloatingPointV<F>
[[nodiscard]] constexpr auto linear_to_srgb(F x) -> F
{
	x = Math::saturate(x);

	return x <= F(0.0031308L)
	    ? F(12.92L) * x
	    : F(1.055L) * Math::pow(x, F(1) / F(2.4L)) - F(0.055L);
}

template<typename F>
requires IsFloatingPointV<F> [[nodiscard]] constexpr auto decode_srgb(F x) -> F
{
	return x < F(0) ? -srgb_to_linear(-x) : srgb_to_linear(x);
}

template<typename F>
requires IsFloatingPointV<F> [[nodiscard]] constexpr auto encode_srgb(F x) -> F
{
	F const magnitude = Math::max(x, -x);
	F const encoded = magnitude <= F(0.0031308L)
	    ? F(12.92L) * magnitude
	    : F(1.055L) * Math::pow(magnitude, F(1) / F(2.4L)) - F(0.055L);
	return x < F(0) ? -encoded : encoded;
}

template<typename F>
requires IsFloatingPointV<F>
[[nodiscard]] constexpr auto linear_rgb_to_xyz(Array<F, 3> const &rgb)
    -> Array<F, 3>
{
	return {
		F(0.4123908L) * rgb[0] + F(0.3575843L) * rgb[1]
		    + F(0.1804808L) * rgb[2],
		F(0.2126390L) * rgb[0] + F(0.7151687L) * rgb[1]
		    + F(0.0721923L) * rgb[2],
		F(0.0193308L) * rgb[0] + F(0.1191948L) * rgb[1]
		    + F(0.9505322L) * rgb[2],
	};
}

template<typename F>
requires IsFloatingPointV<F>
[[nodiscard]] constexpr auto xyz_to_linear_rgb(F x, F y, F z) -> Array<F, 3>
{
	return {
		F(3.2409699L) * x - F(1.5373832L) * y - F(0.4986108L) * z,
		-F(0.9692436L) * x + F(1.8759675L) * y + F(0.0415551L) * z,
		F(0.0556301L) * x - F(0.2039770L) * y + F(1.0569715L) * z,
	};
}

// OKLab conversion

template<typename F>
requires IsFloatingPointV<F>
[[nodiscard]] constexpr auto oklab_to_linear_rgb(F L, F A, F B) noexcept
    -> Array<F, 3>
{
	F l = L + F(0.3963377774L) * A + F(0.2158037573L) * B;
	F m = L - F(0.1055613458L) * A - F(0.0638541728L) * B;
	F s = L - F(0.0894841775L) * A - F(1.2914855480L) * B;

	l = l * l * l;
	m = m * m * m;
	s = s * s * s;

	return {
		+F(4.0767416621L) * l - F(3.3077115913L) * m + F(0.2309699292L) * s,

		-F(1.2684380046L) * l + F(2.6097574011L) * m - F(0.3413193965L) * s,

		-F(0.0041960863L) * l - F(0.7034186147L) * m + F(1.7076147010L) * s,
	};
}

template<typename F>
requires IsFloatingPointV<F>
[[nodiscard]] constexpr auto srgb_to_hsv(F r, F g, F b) -> Array<F, 3>
{
	F const max = Math::max(r, Math::max(g, b));
	F const min = Math::min(r, Math::min(g, b));
	F const delta = max - min;

	F const h = rgb_hue(r, g, b, max, delta);
	F const s = max == F(0) ? F(0) : delta / max;

	return { h, s, max };
}

template<typename F>
requires IsFloatingPointV<F>
[[nodiscard]] constexpr auto hsv_to_srgb(F h, F s, F v, bool bounded = true)
    -> Array<F, 3>
{
	h = Math::wrap_turns(h);
	if (bounded) {
		s = Math::saturate(s);
		v = Math::saturate(v);
	}

	F const c = v * s;
	F const m = v - c;

	auto const rgb = hue_to_rgb(h, c);

	return { rgb[0] + m, rgb[1] + m, rgb[2] + m };
}

template<typename F>
requires IsFloatingPointV<F>
[[nodiscard]] constexpr auto srgb_to_hsl(F r, F g, F b, bool bounded = true)
    -> Array<F, 3>
{
	F const max = Math::max(r, Math::max(g, b));
	F const min = Math::min(r, Math::min(g, b));
	F const delta = max - min;

	F const l = (max + min) * F(0.5L);
	F const h = rgb_hue(r, g, b, max, delta);

	F const offset = F(2) * l - F(1);
	F const d = F(1) - Math::max(offset, -offset);
	F const s = delta == F(0) || d == F(0) || (bounded && d < F(0)) ? F(0)
	                                                                : delta / d;

	return { h, s, l };
}

template<typename F>
requires IsFloatingPointV<F>
[[nodiscard]] constexpr auto hsl_to_srgb(F h, F s, F l, bool bounded = true)
    -> Array<F, 3>
{
	h = Math::wrap_turns(h);
	if (bounded) {
		s = Math::saturate(s);
		l = Math::saturate(l);
	}

	F const offset = F(2) * l - F(1);
	F const c = (F(1) - Math::max(offset, -offset)) * s;
	F const m = l - c * F(0.5L);

	auto const rgb = hue_to_rgb(h, c);

	return { rgb[0] + m, rgb[1] + m, rgb[2] + m };
}

template<typename F>
requires IsFloatingPointV<F>
[[nodiscard]] inline auto linear_rgb_to_oklab(Array<F, 3> const &rgb)
    -> Array<F, 3>
{
	F const r = rgb[0];
	F const g = rgb[1];
	F const b = rgb[2];

	F const l = Math::cbrt(
	    F(0.4122214708L) * r + F(0.5363325363L) * g + F(0.0514459929L) * b);

	F const m = Math::cbrt(
	    F(0.2119034982L) * r + F(0.6806995451L) * g + F(0.1073969566L) * b);

	F const s = Math::cbrt(
	    F(0.0883024619L) * r + F(0.2817188376L) * g + F(0.6299787005L) * b);

	return {
		F(0.2104542553L) * l + F(0.7936177850L) * m - F(0.0040720468L) * s,

		F(1.9779984951L) * l - F(2.4285922050L) * m + F(0.4505937099L) * s,

		F(0.0259040371L) * l + F(0.7827717662L) * m - F(0.8086757660L) * s,
	};
}

template<typename F>
requires IsFloatingPointV<F>
[[nodiscard]] inline auto oklab_to_oklch(Array<F, 3> const &lab) -> Array<F, 3>
{
	F const L = lab[0];
	F const A = lab[1];
	F const B = lab[2];

	F const C = Math::hypot(A, B);

	if (C < F(1e-6L))
		return { L, F(0), F(0) };

	F const H = Math::wrap_turns(Math::atan2(B, A) / Math::TauV<F>);

	return { L, C, H };
}

template<typename F>
requires IsFloatingPointV<F>
[[nodiscard]] constexpr bool is_in_gamut(F r, F g, F b) noexcept
{
	constexpr F epsilon = F(1e-6L);

	return r >= -epsilon && r <= F(1) + epsilon && g >= -epsilon
	    && g <= F(1) + epsilon && b >= -epsilon && b <= F(1) + epsilon;
}

template<typename F>
requires IsFloatingPointV<F>
[[nodiscard]] constexpr bool is_in_gamut(Array<F, 3> const &rgb) noexcept
{
	return is_in_gamut(rgb[0], rgb[1], rgb[2]);
}

template<typename F>
requires IsFloatingPointV<F>
[[nodiscard]] inline auto map_oklch_to_linear_rgb(F L, F C, F H) -> Array<F, 3>
{
	L = Math::saturate(L);
	C = Math::isfinite(C) && C > F(0) ? C : F(0);
	H = Math::wrap_turns(H);

	if (L <= F(0))
		return { F(0), F(0), F(0) };

	if (L >= F(1))
		return { F(1), F(1), F(1) };

	C = Math::min(C, F(0.5L));

	F const angle = H * Math::TauV<F>;
	F const ca = Math::cos(angle);
	F const sa = Math::sin(angle);

	auto const rgb = oklab_to_linear_rgb(L, C * ca, C * sa);

	if (is_in_gamut(rgb))
		return rgb;

	// Reduce chroma while preserving lightness and hue.

	F lo = F(0);
	F hi = C;

	for (int i = 0; i < 24; ++i) {
		F const mid = (lo + hi) * F(0.5L);

		auto const candidate = oklab_to_linear_rgb(L, mid * ca, mid * sa);

		if (is_in_gamut(candidate))
			lo = mid;
		else
			hi = mid;
	}

	return oklab_to_linear_rgb(L, lo * ca, lo * sa);
}

template<typename F>
requires IsFloatingPointV<F>
[[nodiscard]] inline auto map_oklab_to_linear_rgb(F L, F A, F B) -> Array<F, 3>
{
	L = Math::saturate(L);

	auto const rgb = oklab_to_linear_rgb(L, A, B);

	if (is_in_gamut(rgb))
		return rgb;

	F const C = Math::hypot(A, B);

	if (!Math::isfinite(C) || C < F(1e-6L))
		return map_oklch_to_linear_rgb(L, F(0), F(0));

	F const H = Math::atan2(B, A) / Math::TauV<F>;

	return map_oklch_to_linear_rgb(L, C, H);
}

template<typename F>
requires IsFloatingPointV<F>
[[nodiscard]] inline auto oklch_to_oklab(F L, F C, F H) -> Array<F, 3>
{
	F const angle = Math::wrap_turns(H) * Math::TauV<F>;
	return { L, C * Math::cos(angle), C * Math::sin(angle) };
}

template<typename F>
requires IsFloatingPointV<F>
[[nodiscard]] inline auto oklch_to_linear_rgb(F L, F C, F H) -> Array<F, 3>
{
	auto const lab = oklch_to_oklab(L, C, H);
	return oklab_to_linear_rgb(lab[0], lab[1], lab[2]);
}

template<typename F>
requires IsFloatingPointV<F>
[[nodiscard]] inline auto oklch_to_linear_rgb_for_clipping(F L, F C, F H)
    -> Array<F, 3>
{
	L = Math::saturate(L);
	C = Math::isfinite(C) && C > F(0) ? C : F(0);
	H = Math::wrap_turns(H) * Math::TauV<F>;

	return oklab_to_linear_rgb(L, C * Math::cos(H), C * Math::sin(H));
}

template<typename F>
requires IsFloatingPointV<F>
[[nodiscard]] inline bool is_oklch_in_gamut(F L, F C, F H)
{
	H = Math::wrap_turns(H) * Math::TauV<F>;

	return is_in_gamut(
	    oklab_to_linear_rgb(L, C * Math::cos(H), C * Math::sin(H)));
}

} // namespace CL::ColorMath
