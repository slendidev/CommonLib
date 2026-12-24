export module CommonLib:Color;

import :Array;
import :ColorMath;
import :Format;
import :Math;
import :StringView;
import :Types;
import :TypeTraits;

export namespace CL {

namespace Colors {

struct rgba8 {
	using Channel = u8;

	u32 value { 0x000000ffu };

	constexpr bool operator==(rgba8 const &) const = default;
};

template<typename T> struct srgb {
	using Channel = T;

	T r { };
	T g { };
	T b { };
	T alpha { 1 };

	constexpr bool operator==(srgb const &) const = default;
};

// RGB channels are extended-range linear sRGB. Alpha is straight.
template<typename T> struct linear_rgb {
	using Channel = T;

	T r { };
	T g { };
	T b { };
	T alpha { 1 };

	constexpr bool operator==(linear_rgb const &) const = default;
};

// Hue is measured in turns.
template<typename T> struct hsv {
	using Channel = T;

	T h { };
	T s { };
	T v { };
	T alpha { 1 };

	constexpr bool operator==(hsv const &) const = default;
};

// Hue is measured in turns.
template<typename T> struct hsl {
	using Channel = T;

	T h { };
	T s { };
	T l { };
	T alpha { 1 };

	constexpr bool operator==(hsl const &) const = default;
};

template<typename T> struct oklab {
	using Channel = T;

	T l { };
	T a { };
	T b { };
	T alpha { 1 };

	constexpr bool operator==(oklab const &) const = default;
};

// Hue is measured in turns.
template<typename T> struct oklch {
	using Channel = T;

	T l { };
	T c { };
	T h { };
	T alpha { 1 };

	constexpr bool operator==(oklch const &) const = default;
};

// CIE XYZ with a D65 reference white.
template<typename T> struct xyz {
	using Channel = T;

	T x { };
	T y { };
	T z { };
	T alpha { 1 };

	constexpr bool operator==(xyz const &) const = default;
};

} // namespace Colors

template<typename Storage = Colors::rgba8>
requires requires { typename Storage::Channel; } struct Color {
	using Representation = Storage;

private:
	using Channel = typename Storage::Channel;
	static constexpr bool Packed = IsSameV<Storage, Colors::rgba8>;
	template<template<typename> typename Space>
	static constexpr bool Stores = IsSameV<Storage, Space<Channel>>;

	static constexpr bool Linear = Stores<Colors::linear_rgb>;

	static_assert(Packed
	        || (IsFloatingPointV<Channel>
	            && (Stores<Colors::srgb> || Linear || Stores<Colors::hsv>
	                || Stores<Colors::hsl> || Stores<Colors::oklab>
	                || Stores<Colors::oklch> || Stores<Colors::xyz>)),
	    "Color requires a storage type from CL::Colors");

public:
	using Scalar = decltype([] {
		if constexpr (Packed)
			return f32(0);
		else
			return Channel(0);
	}());
	using Alpha = decltype([] {
		if constexpr (Packed)
			return u8 { 255 };
		else
			return Scalar(1);
	}());
	static constexpr Alpha Opaque = static_cast<Alpha>(Packed ? 255 : 1);

	constexpr Color() = default;

	explicit constexpr Color(Storage storage)
	    : m_storage { storage }
	{
	}

	constexpr Color(u32 rgba)
	requires Packed
	    : m_storage { rgba }
	{
	}

	constexpr Color(u8 r, u8 g, u8 b, u8 a = 0xff)
	requires Packed
	    : m_storage { pack(r, g, b, a) }
	{
	}

	constexpr Color(Scalar r, Scalar g, Scalar b, Scalar a = Scalar(1))
	    : Color { from_rgb_channels({ r, g, b }, a) }
	{
	}

	template<typename Other> explicit constexpr Color(Color<Other> const &other)
	{
		auto const rgb = other.as_linear_rgb();
		*this = from_linear_channels(
		    { Scalar(rgb[0]), Scalar(rgb[1]), Scalar(rgb[2]) },
		    Scalar(other.af()));
	}

	[[nodiscard]] constexpr auto representation() const -> Storage
	{
		return m_storage;
	}

	[[nodiscard]] auto to_rgba8() const -> Color<Colors::rgba8>
	{
		if constexpr (Packed)
			return *this;
		else
			return Color<Colors::rgba8> { *this };
	}

	// Comparison

	constexpr bool operator==(Color const &) const = default;

	// Packed representations

	[[nodiscard]] constexpr auto as_u32() const -> u32
	requires Packed
	{
		return m_storage.value;
	}

	[[nodiscard]] constexpr auto as_argb() const -> u32
	requires Packed
	{
		return (m_storage.value >> 8) | (m_storage.value << 24);
	}

	[[nodiscard]] constexpr auto as_bgra() const -> u32
	requires Packed
	{
		return pack(b(), g(), r(), a());
	}

	[[nodiscard]] constexpr auto as_abgr() const -> u32
	requires Packed
	{
		return pack(a(), b(), g(), r());
	}

	[[nodiscard]] static constexpr auto from_argb(u32 argb) -> Color
	requires Packed
	{
		return Color { (argb << 8) | (argb >> 24) };
	}

	[[nodiscard]] static constexpr auto from_bgra(u32 bgra) -> Color
	requires Packed
	{
		return Color {
			u8(bgra >> 8),
			u8(bgra >> 16),
			u8(bgra >> 24),
			u8(bgra),
		};
	}

	[[nodiscard]] static constexpr auto from_abgr(u32 abgr) -> Color
	requires Packed
	{
		return Color {
			u8(abgr),
			u8(abgr >> 8),
			u8(abgr >> 16),
			u8(abgr >> 24),
		};
	}

	// Channel access

	[[nodiscard]] constexpr auto r() const
	{
		if constexpr (Packed)
			return u8(m_storage.value >> 24);
		else if constexpr (Linear)
			return m_storage.r;
		else
			return rf();
	}

	[[nodiscard]] constexpr auto g() const
	{
		if constexpr (Packed)
			return u8(m_storage.value >> 16);
		else if constexpr (Linear)
			return m_storage.g;
		else
			return gf();
	}

	[[nodiscard]] constexpr auto b() const
	{
		if constexpr (Packed)
			return u8(m_storage.value >> 8);
		else if constexpr (Linear)
			return m_storage.b;
		else
			return bf();
	}

	[[nodiscard]] constexpr auto a() const -> Alpha
	{
		if constexpr (Packed)
			return u8(m_storage.value);
		else
			return Scalar(m_storage.alpha);
	}

	constexpr void r(u8 v)
	requires Packed
	{
		m_storage.value = (m_storage.value & 0x00ffffffu) | (u32(v) << 24);
	}

	constexpr void g(u8 v)
	requires Packed
	{
		m_storage.value = (m_storage.value & 0xff00ffffu) | (u32(v) << 16);
	}

	constexpr void b(u8 v)
	requires Packed
	{
		m_storage.value = (m_storage.value & 0xffff00ffu) | (u32(v) << 8);
	}

	constexpr void a(u8 v)
	requires Packed
	{
		m_storage.value = (m_storage.value & 0xffffff00u) | u32(v);
	}

	[[nodiscard]] constexpr auto rf() const -> Scalar { return as_rgb()[0]; }
	[[nodiscard]] constexpr auto gf() const -> Scalar { return as_rgb()[1]; }
	[[nodiscard]] constexpr auto bf() const -> Scalar { return as_rgb()[2]; }
	[[nodiscard]] constexpr auto af() const -> Scalar
	{
		return normalized_alpha(a());
	}

	// RGB

	[[nodiscard]] constexpr auto as_rgb() const -> Array<Scalar, 3>
	{
		if constexpr (Packed)
			return { r() / Scalar(255), g() / Scalar(255), b() / Scalar(255) };
		else if constexpr (Stores<Colors::srgb>)
			return { Scalar(m_storage.r), Scalar(m_storage.g),
				Scalar(m_storage.b) };
		else if constexpr (Stores<Colors::hsv>)
			return ColorMath::hsv_to_srgb(Scalar(m_storage.h),
			    Scalar(m_storage.s), Scalar(m_storage.v), false);
		else if constexpr (Stores<Colors::hsl>)
			return ColorMath::hsl_to_srgb(Scalar(m_storage.h),
			    Scalar(m_storage.s), Scalar(m_storage.l), false);
		else {
			auto const rgb = as_linear_rgb();
			return { ColorMath::encode_srgb(rgb[0]),
				ColorMath::encode_srgb(rgb[1]),
				ColorMath::encode_srgb(rgb[2]) };
		}
	}

	[[nodiscard]] constexpr auto as_rgba() const -> Array<Scalar, 4>
	{
		auto const rgb = as_rgb();
		return { rgb[0], rgb[1], rgb[2], af() };
	}

	[[nodiscard]] constexpr auto as_rgb8() const -> Array<u8, 3>
	{
		auto const rgba = as_rgba8();
		return { rgba[0], rgba[1], rgba[2] };
	}

	[[nodiscard]] constexpr auto as_rgba8() const -> Array<u8, 4>
	{
		if constexpr (Packed)
			return { r(), g(), b(), a() };
		else
			return to_rgba8().as_rgba8();
	}

	// Linear RGB

	[[nodiscard]] constexpr auto as_linear_rgb() const -> Array<Scalar, 3>
	{
		if constexpr (Linear)
			return { Scalar(m_storage.r), Scalar(m_storage.g),
				Scalar(m_storage.b) };
		else if constexpr (Stores<Colors::oklab>)
			return ColorMath::oklab_to_linear_rgb(
			    Scalar(m_storage.l), Scalar(m_storage.a), Scalar(m_storage.b));
		else if constexpr (Stores<Colors::oklch>)
			return ColorMath::oklch_to_linear_rgb(
			    Scalar(m_storage.l), Scalar(m_storage.c), Scalar(m_storage.h));
		else if constexpr (Stores<Colors::xyz>)
			return ColorMath::xyz_to_linear_rgb(
			    Scalar(m_storage.x), Scalar(m_storage.y), Scalar(m_storage.z));
		else {
			auto const rgb = as_rgb();
			return { ColorMath::decode_srgb(rgb[0]),
				ColorMath::decode_srgb(rgb[1]),
				ColorMath::decode_srgb(rgb[2]) };
		}
	}

	[[nodiscard]] constexpr auto as_linear_rgba() const -> Array<Scalar, 4>
	{
		auto const rgb = as_linear_rgb();
		return { rgb[0], rgb[1], rgb[2], af() };
	}

	[[nodiscard]] static constexpr auto from_linear_rgb(
	    Scalar r, Scalar g, Scalar b, Alpha a = Opaque) -> Color
	{
		return from_linear_channels({ r, g, b }, normalized_alpha(a));
	}

	// HSV

	[[nodiscard]] constexpr auto as_hsv() const -> Array<Scalar, 3>
	{
		if constexpr (Stores<Colors::hsv>)
			return { Scalar(m_storage.h), Scalar(m_storage.s),
				Scalar(m_storage.v) };
		auto const rgb = as_rgb();
		return ColorMath::srgb_to_hsv(rgb[0], rgb[1], rgb[2]);
	}

	[[nodiscard]] static constexpr auto from_hsv(
	    Scalar h, Scalar s, Scalar v, Alpha a = Opaque) -> Color
	{
		if constexpr (Stores<Colors::hsv>)
			return from_channels({ h, s, v }, normalized_alpha(a));
		return from_rgb_channels(
		    ColorMath::hsv_to_srgb(h, s, v, Packed), normalized_alpha(a));
	}

	// HSL

	[[nodiscard]] constexpr auto as_hsl() const -> Array<Scalar, 3>
	{
		if constexpr (Stores<Colors::hsl>)
			return { Scalar(m_storage.h), Scalar(m_storage.s),
				Scalar(m_storage.l) };
		auto const rgb = as_rgb();
		return ColorMath::srgb_to_hsl(rgb[0], rgb[1], rgb[2], Packed);
	}

	[[nodiscard]] static constexpr auto from_hsl(
	    Scalar h, Scalar s, Scalar l, Alpha a = Opaque) -> Color
	{
		if constexpr (Stores<Colors::hsl>)
			return from_channels({ h, s, l }, normalized_alpha(a));
		return from_rgb_channels(
		    ColorMath::hsl_to_srgb(h, s, l, Packed), normalized_alpha(a));
	}

	// OKLab

	[[nodiscard]] auto as_oklab() const -> Array<Scalar, 3>
	{
		if constexpr (Stores<Colors::oklab>)
			return { Scalar(m_storage.l), Scalar(m_storage.a),
				Scalar(m_storage.b) };
		if constexpr (Stores<Colors::oklch>)
			return ColorMath::oklch_to_oklab(
			    Scalar(m_storage.l), Scalar(m_storage.c), Scalar(m_storage.h));
		return ColorMath::linear_rgb_to_oklab(as_linear_rgb());
	}

	[[nodiscard]] static auto from_oklab(
	    Scalar L, Scalar A, Scalar B, Alpha a = Opaque) -> Color
	{
		Scalar const alpha = normalized_alpha(a);
		if constexpr (Packed)
			return from_linear_channels(
			    ColorMath::map_oklab_to_linear_rgb(L, A, B), alpha);
		else if constexpr (Stores<Colors::oklab>)
			return from_channels({ L, A, B }, alpha);
		else if constexpr (Stores<Colors::oklch>)
			return from_channels(
			    ColorMath::oklab_to_oklch(Array<Scalar, 3> { L, A, B }), alpha);
		else
			return from_linear_channels(
			    ColorMath::oklab_to_linear_rgb(L, A, B), alpha);
	}

	// OKLCH

	[[nodiscard]] auto as_oklch() const -> Array<Scalar, 3>
	{
		if constexpr (Stores<Colors::oklch>)
			return { Scalar(m_storage.l), Scalar(m_storage.c),
				Scalar(m_storage.h) };
		return ColorMath::oklab_to_oklch(as_oklab());
	}

	[[nodiscard]] static auto from_oklch(
	    Scalar L, Scalar C, Scalar H, Alpha a = Opaque) -> Color
	{
		Scalar const alpha = normalized_alpha(a);
		if constexpr (Packed)
			return from_linear_channels(
			    ColorMath::map_oklch_to_linear_rgb(L, C, H), alpha);
		else if constexpr (Stores<Colors::oklch>)
			return from_channels({ L, C, Math::wrap_turns(H) }, alpha);
		else {
			auto const lab = ColorMath::oklch_to_oklab(L, C, H);
			return from_oklab(lab[0], lab[1], lab[2], a);
		}
	}

	[[nodiscard]] static auto from_oklch_clipped(
	    Scalar L, Scalar C, Scalar H, Alpha a = Opaque) -> Color
	{
		auto const rgb = ColorMath::oklch_to_linear_rgb_for_clipping(L, C, H);
		return from_linear_channels(
		    { Math::saturate(rgb[0]), Math::saturate(rgb[1]),
		        Math::saturate(rgb[2]) },
		    normalized_alpha(a));
	}

	// Gamut

	[[nodiscard]] static constexpr bool is_in_gamut(
	    Scalar r, Scalar g, Scalar b) noexcept
	{
		return ColorMath::is_in_gamut(r, g, b);
	}

	[[nodiscard]] static constexpr bool is_in_gamut(
	    Array<Scalar, 3> const &rgb) noexcept
	{
		return is_in_gamut(rgb[0], rgb[1], rgb[2]);
	}

	[[nodiscard]] static bool is_oklab_in_gamut(Scalar L, Scalar A, Scalar B)
	{
		return is_in_gamut(ColorMath::oklab_to_linear_rgb(L, A, B));
	}

	[[nodiscard]] static bool is_oklch_in_gamut(Scalar L, Scalar C, Scalar H)
	{
		return ColorMath::is_oklch_in_gamut(L, C, H);
	}

	// Alpha

	[[nodiscard]] constexpr bool is_opaque() const { return a() == Opaque; }

	[[nodiscard]] constexpr bool is_transparent() const { return a() == 0; }

	[[nodiscard]] constexpr bool is_translucent() const
	{
		return !is_opaque() && !is_transparent();
	}

	[[nodiscard]] constexpr auto with_alpha(Alpha alpha) const -> Color
	{
		auto result = *this;
		if constexpr (Packed)
			result.a(alpha);
		else
			result.m_storage.alpha = Channel(Math::saturate(alpha));
		return result;
	}

	[[nodiscard]] constexpr auto with_alphaf(Scalar alpha) const -> Color
	{
		return with_alpha(storage_alpha(alpha));
	}

	[[nodiscard]] constexpr auto fade(Scalar amount) const -> Color
	{
		return with_alphaf(af() * Math::saturate(amount));
	}

	[[nodiscard]] constexpr auto premultiply_alpha() const -> Color
	{
		return scale_rgb(af());
	}

	[[nodiscard]] constexpr auto unpremultiply_alpha() const -> Color
	{
		if (a() == 0)
			return transparent();

		auto const rgb = as_rgb();
		return from_rgb_channels(
		    { rgb[0] / af(), rgb[1] / af(), rgb[2] / af() }, af());
	}

	// Color manipulation

	[[nodiscard]] auto lighten(Scalar amount) const -> Color
	{
		auto const lch = as_oklch();

		return from_oklch(lch[0] + amount, lch[1], lch[2], a());
	}

	[[nodiscard]] auto darken(Scalar amount) const -> Color
	{
		return lighten(-amount);
	}

	[[nodiscard]] auto saturate(Scalar amount) const -> Color
	{
		auto const lch = as_oklch();

		return from_oklch(
		    lch[0], Math::max(Scalar(0), lch[1] + amount), lch[2], a());
	}

	[[nodiscard]] auto desaturate(Scalar amount) const -> Color
	{
		return saturate(-amount);
	}

	[[nodiscard]] auto rotate_hue(Scalar amount) const -> Color
	{
		auto const lch = as_oklch();

		return from_oklch(lch[0], lch[1], lch[2] + amount, a());
	}

	[[nodiscard]] auto complement() const -> Color
	{
		return rotate_hue(Scalar(0.5L));
	}

	[[nodiscard]] constexpr auto invert() const -> Color
	{
		auto const rgb = as_rgb();
		return from_rgb_channels(
		    { Scalar(1) - rgb[0], Scalar(1) - rgb[1], Scalar(1) - rgb[2] },
		    af());
	}

	[[nodiscard]] constexpr auto grayscale() const -> Color
	{
		Scalar const y = luminance();

		return from_linear_rgb(y, y, y, a());
	}

	[[nodiscard]] auto grayscale_oklab() const -> Color
	{
		auto const lab = as_oklab();

		return from_oklab(lab[0], Scalar(0), Scalar(0), a());
	}

	// Interpolation

	[[nodiscard]] static constexpr auto lerp_rgb(Color x, Color y, Scalar t)
	    -> Color
	{
		t = Math::saturate(t);

		auto const lhs = x.as_rgb();
		auto const rhs = y.as_rgb();
		return from_rgb_channels(
		    {
		        Math::lerp(lhs[0], rhs[0], t),
		        Math::lerp(lhs[1], rhs[1], t),
		        Math::lerp(lhs[2], rhs[2], t),
		    },
		    Math::lerp(x.af(), y.af(), t));
	}

	[[nodiscard]] static constexpr auto lerp_linear(Color x, Color y, Scalar t)
	    -> Color
	{
		t = Math::saturate(t);

		if (t == Scalar(0))
			return x;

		if (t == Scalar(1))
			return y;

		auto const lhs = x.as_linear_rgb();
		auto const rhs = y.as_linear_rgb();

		return from_linear_rgb(Math::lerp(lhs[0], rhs[0], t),
		    Math::lerp(lhs[1], rhs[1], t), Math::lerp(lhs[2], rhs[2], t),
		    storage_alpha(Math::lerp(x.af(), y.af(), t)));
	}

	[[nodiscard]] static auto lerp_oklab(Color x, Color y, Scalar t) -> Color
	{
		t = Math::saturate(t);

		if (t == Scalar(0))
			return x;

		if (t == Scalar(1))
			return y;

		auto const lhs = x.as_oklab();
		auto const rhs = y.as_oklab();

		return from_oklab(Math::lerp(lhs[0], rhs[0], t),
		    Math::lerp(lhs[1], rhs[1], t), Math::lerp(lhs[2], rhs[2], t),
		    storage_alpha(Math::lerp(x.af(), y.af(), t)));
	}

	[[nodiscard]] static auto lerp_oklch(Color x, Color y, Scalar t) -> Color
	{
		t = Math::saturate(t);

		if (t == Scalar(0))
			return x;

		if (t == Scalar(1))
			return y;

		auto const lhs = x.as_oklch();
		auto const rhs = y.as_oklch();

		Scalar h1 = lhs[2];
		Scalar h2 = rhs[2];

		if (lhs[1] < Scalar(1e-6L))
			h1 = h2;

		if (rhs[1] < Scalar(1e-6L))
			h2 = h1;

		return from_oklch(Math::lerp(lhs[0], rhs[0], t),
		    Math::lerp(lhs[1], rhs[1], t), Math::lerp_turns(h1, h2, t),
		    storage_alpha(Math::lerp(x.af(), y.af(), t)));
	}

	[[nodiscard]] static constexpr auto lerp_hsv(Color x, Color y, Scalar t)
	    -> Color
	{
		t = Math::saturate(t);

		if (t == Scalar(0))
			return x;

		if (t == Scalar(1))
			return y;

		auto const lhs = x.as_hsv();
		auto const rhs = y.as_hsv();

		Scalar h1 = lhs[0];
		Scalar h2 = rhs[0];

		if (lhs[1] == Scalar(0))
			h1 = h2;

		if (rhs[1] == Scalar(0))
			h2 = h1;

		return from_hsv(Math::lerp_turns(h1, h2, t),
		    Math::lerp(lhs[1], rhs[1], t), Math::lerp(lhs[2], rhs[2], t),
		    storage_alpha(Math::lerp(x.af(), y.af(), t)));
	}

	[[nodiscard]] static auto lerp(Color x, Color y, Scalar t) -> Color
	{
		return lerp_oklab(x, y, t);
	}

	[[nodiscard]] auto lerp(Color other, Scalar t) const -> Color
	{
		return lerp(*this, other, t);
	}

	// Alpha compositing

	[[nodiscard]] constexpr auto blend_over(Color background) const -> Color
	{
		if (is_opaque())
			return *this;

		if (is_transparent())
			return background;

		Scalar const sa = af();
		Scalar const da = background.af();
		Scalar const dw = da * (Scalar(1) - sa);
		Scalar const oa = sa + dw;

		if (oa <= Scalar(0))
			return transparent();

		auto const src = as_linear_rgb();
		auto const dst = background.as_linear_rgb();

		return from_linear_rgb((src[0] * sa + dst[0] * dw) / oa,
		    (src[1] * sa + dst[1] * dw) / oa, (src[2] * sa + dst[2] * dw) / oa,
		    storage_alpha(oa));
	}

	[[nodiscard]] constexpr auto blend_over_srgb(Color background) const
	    -> Color
	{
		if (is_opaque())
			return *this;

		if (is_transparent())
			return background;

		Scalar const sa = af();
		Scalar const da = background.af();
		Scalar const dw = da * (Scalar(1) - sa);
		Scalar const oa = sa + dw;

		if (oa <= Scalar(0))
			return transparent();

		auto const src = as_rgb();
		auto const dst = background.as_rgb();
		return from_rgb_channels(
		    {
		        (src[0] * sa + dst[0] * dw) / oa,
		        (src[1] * sa + dst[1] * dw) / oa,
		        (src[2] * sa + dst[2] * dw) / oa,
		    },
		    oa);
	}

	// Color analysis

	[[nodiscard]] constexpr auto luminance() const -> Scalar
	{
		auto const rgb = as_linear_rgb();

		return Scalar(0.2126L) * rgb[0] + Scalar(0.7152L) * rgb[1]
		    + Scalar(0.0722L) * rgb[2];
	}

	[[nodiscard]] auto lightness() const -> Scalar { return as_oklab()[0]; }

	[[nodiscard]] auto chroma() const -> Scalar { return as_oklch()[1]; }

	[[nodiscard]] auto hue() const -> Scalar { return as_oklch()[2]; }

	[[nodiscard]] constexpr auto brightness() const -> Scalar
	{
		auto const rgb = as_rgb();
		return Math::max(rgb[0], Math::max(rgb[1], rgb[2]));
	}

	[[nodiscard]] auto contrast_ratio(Color other) const -> Scalar
	{
		Scalar const l1 = luminance();
		Scalar const l2 = other.luminance();

		return (Math::max(l1, l2) + Scalar(0.05L))
		    / (Math::min(l1, l2) + Scalar(0.05L));
	}

	[[nodiscard]] bool is_dark() const
	{
		return luminance() < Scalar(0.1791287847L);
	}

	[[nodiscard]] bool is_light() const { return !is_dark(); }

	[[nodiscard]] constexpr bool is_grayscale() const
	{
		auto const rgb = as_rgb();
		return rgb[0] == rgb[1] && rgb[1] == rgb[2];
	}

	[[nodiscard]] auto contrasting_color() const -> Color
	{
		return is_dark() ? white() : black();
	}

	[[nodiscard]] auto distance_squared(Color other) const -> Scalar
	{
		auto const lhs = as_oklab();
		auto const rhs = other.as_oklab();

		Scalar const dL = lhs[0] - rhs[0];
		Scalar const dA = lhs[1] - rhs[1];
		Scalar const dB = lhs[2] - rhs[2];

		return dL * dL + dA * dA + dB * dB;
	}

	[[nodiscard]] auto distance(Color other) const -> Scalar
	{
		return Math::sqrt(distance_squared(other));
	}

	// Common colors

	[[nodiscard]] static constexpr auto transparent() -> Color
	{
		return from_packed(0x00000000u);
	}

	[[nodiscard]] static constexpr auto black() -> Color
	{
		return from_packed(0x000000ffu);
	}

	[[nodiscard]] static constexpr auto white() -> Color
	{
		return from_packed(0xffffffffu);
	}

	[[nodiscard]] static constexpr auto red() -> Color
	{
		return from_packed(0xff0000ffu);
	}

	[[nodiscard]] static constexpr auto green() -> Color
	{
		return from_packed(0x00ff00ffu);
	}

	[[nodiscard]] static constexpr auto blue() -> Color
	{
		return from_packed(0x0000ffffu);
	}

	[[nodiscard]] static constexpr auto cyan() -> Color
	{
		return from_packed(0x00ffffffu);
	}

	[[nodiscard]] static constexpr auto magenta() -> Color
	{
		return from_packed(0xff00ffffu);
	}

	[[nodiscard]] static constexpr auto yellow() -> Color
	{
		return from_packed(0xffff00ffu);
	}

	[[nodiscard]] static constexpr auto gray() -> Color
	{
		return from_packed(0x808080ffu);
	}

private:
	// Packing and quantization

	[[nodiscard]] static constexpr auto pack(u8 r, u8 g, u8 b, u8 a) noexcept
	    -> u32
	{
		return (u32(r) << 24) | (u32(g) << 16) | (u32(b) << 8) | u32(a);
	}

	[[nodiscard]] static constexpr auto quantize(Scalar x) noexcept -> u8
	{
		return static_cast<u8>(Math::saturate(x) * Scalar(255) + Scalar(0.5L));
	}

	[[nodiscard]] static constexpr auto normalized_alpha(Alpha a) -> Scalar
	{
		if constexpr (Packed)
			return a / Scalar(255);
		else
			return a;
	}

	[[nodiscard]] static constexpr auto storage_alpha(Scalar a) -> Alpha
	{
		if constexpr (Packed)
			return quantize(a);
		else
			return Math::saturate(a);
	}

	[[nodiscard]] static constexpr auto from_packed(u32 value) -> Color
	{
		if constexpr (Packed)
			return Color { value };
		else {
			Color<Colors::rgba8> const packed { value };
			return from_rgb_channels(
			    {
			        Scalar(packed.r()) / Scalar(255),
			        Scalar(packed.g()) / Scalar(255),
			        Scalar(packed.b()) / Scalar(255),
			    },
			    Scalar(packed.a()) / Scalar(255));
		}
	}

	[[nodiscard]] constexpr auto scale_rgb(Scalar scale) const -> Color
	{
		auto const rgb = as_rgb();
		return from_rgb_channels(
		    { rgb[0] * scale, rgb[1] * scale, rgb[2] * scale }, af());
	}

	[[nodiscard]] static constexpr auto from_channels(
	    Array<Scalar, 3> const &channels, Scalar alpha) -> Color
	{
		return Color { Storage { Channel(channels[0]), Channel(channels[1]),
			Channel(channels[2]), Channel(Math::saturate(alpha)) } };
	}

	[[nodiscard]] static constexpr auto from_rgb_channels(
	    Array<Scalar, 3> const &rgb, Scalar alpha) -> Color
	{
		if constexpr (Packed)
			return Color { quantize(rgb[0]), quantize(rgb[1]), quantize(rgb[2]),
				quantize(alpha) };
		else if constexpr (Stores<Colors::srgb>)
			return from_channels(rgb, alpha);
		else if constexpr (Stores<Colors::hsv>)
			return from_channels(
			    ColorMath::srgb_to_hsv(rgb[0], rgb[1], rgb[2]), alpha);
		else if constexpr (Stores<Colors::hsl>)
			return from_channels(
			    ColorMath::srgb_to_hsl(rgb[0], rgb[1], rgb[2], false), alpha);
		else
			return from_linear_channels({ ColorMath::decode_srgb(rgb[0]),
			                                ColorMath::decode_srgb(rgb[1]),
			                                ColorMath::decode_srgb(rgb[2]) },
			    alpha);
	}

	[[nodiscard]] static constexpr auto from_linear_channels(
	    Array<Scalar, 3> const &rgb, Scalar alpha) -> Color
	{
		if constexpr (Linear)
			return from_channels(rgb, alpha);
		else if constexpr (Stores<Colors::oklab>)
			return from_channels(ColorMath::linear_rgb_to_oklab(rgb), alpha);
		else if constexpr (Stores<Colors::oklch>)
			return from_channels(
			    ColorMath::oklab_to_oklch(ColorMath::linear_rgb_to_oklab(rgb)),
			    alpha);
		else if constexpr (Stores<Colors::xyz>)
			return from_channels(ColorMath::linear_rgb_to_xyz(rgb), alpha);
		else if constexpr (Packed)
			return from_rgb_channels({ ColorMath::linear_to_srgb(rgb[0]),
			                             ColorMath::linear_to_srgb(rgb[1]),
			                             ColorMath::linear_to_srgb(rgb[2]) },
			    alpha);
		else
			return from_rgb_channels({ ColorMath::encode_srgb(rgb[0]),
			                             ColorMath::encode_srgb(rgb[1]),
			                             ColorMath::encode_srgb(rgb[2]) },
			    alpha);
	}

	Storage m_storage { };
};

Color(u32) -> Color<>;

constexpr auto format_display(Color<> color, auto &formatter, StringView spec)
    -> FormatResult
{
	auto const hex {
		color.is_opaque() ? format_fixed<9>("#{:06x}", color.as_u32() >> 8)
		                  : format_fixed<9>("#{:08x}", color.as_u32()),
	};
	return format_display(hex.view(), formatter, spec);
}

static_assert(sizeof(Color<>) == sizeof(u32));

static_assert(Color<>::red().as_u32() == 0xff0000ffu);
static_assert(Color<>::green().as_u32() == 0x00ff00ffu);
static_assert(Color<>::blue().as_u32() == 0x0000ffffu);
static_assert(Color<>::black().as_u32() == 0x000000ffu);
static_assert(Color<>::white().as_u32() == 0xffffffffu);

static_assert(Color(0).as_u32() == 0u);
static_assert(Color { 1.f, 1.f, 1.f }.as_u32() == 0xffffffffu);
static_assert(Color { 0x12345678u }.as_argb() == 0x78123456u);
static_assert(Color { 0x12345678u }.as_bgra() == 0x56341278u);
static_assert(Color { 0x12345678u }.as_abgr() == 0x78563412u);

static_assert(Color<>::from_hsv(0.f, 1.f, 1.f) == Color<>::red());
static_assert(Color<>::from_hsl(0.f, 1.f, 0.5f) == Color<>::red());

} // namespace CL
