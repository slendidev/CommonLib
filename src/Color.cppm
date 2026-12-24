export module CommonLib:Color;

import :Array;
import :Format;
import :Math;
import :StringView;
import :Types;

export namespace CL {

struct Color {
	constexpr Color() = default;

	constexpr Color(u32 rgba)
	    : m_rgba { rgba }
	{
	}

	constexpr Color(u8 r, u8 g, u8 b, u8 a = 0xff)
	    : m_rgba { (u32(r) << 24) | (u32(g) << 16) | (u32(b) << 8) | u32(a) }
	{
	}

	constexpr Color(f32 r, f32 g, f32 b, f32 a = 1.f)
	    : Color {
		    quantize(r),
		    quantize(g),
		    quantize(b),
		    quantize(a),
	    }
	{
	}

	// Comparison

	constexpr bool operator==(Color const &) const = default;

	// Packed representations

	[[nodiscard]] constexpr auto as_u32() const -> u32 { return m_rgba; }

	[[nodiscard]] constexpr auto as_argb() const -> u32
	{
		return (m_rgba >> 8) | (m_rgba << 24);
	}

	[[nodiscard]] constexpr auto as_bgra() const -> u32
	{
		return pack(b(), g(), r(), a());
	}

	[[nodiscard]] constexpr auto as_abgr() const -> u32
	{
		return pack(a(), b(), g(), r());
	}

	[[nodiscard]] static constexpr auto from_argb(u32 argb) -> Color
	{
		return Color { (argb << 8) | (argb >> 24) };
	}

	[[nodiscard]] static constexpr auto from_bgra(u32 bgra) -> Color
	{
		return Color {
			u8(bgra >> 8),
			u8(bgra >> 16),
			u8(bgra >> 24),
			u8(bgra),
		};
	}

	[[nodiscard]] static constexpr auto from_abgr(u32 abgr) -> Color
	{
		return Color {
			u8(abgr),
			u8(abgr >> 8),
			u8(abgr >> 16),
			u8(abgr >> 24),
		};
	}

	// Channel access

	[[nodiscard]] constexpr auto r() const -> u8 { return u8(m_rgba >> 24); }
	[[nodiscard]] constexpr auto g() const -> u8 { return u8(m_rgba >> 16); }
	[[nodiscard]] constexpr auto b() const -> u8 { return u8(m_rgba >> 8); }
	[[nodiscard]] constexpr auto a() const -> u8 { return u8(m_rgba); }

	constexpr void r(u8 v) { m_rgba = (m_rgba & 0x00ffffffu) | (u32(v) << 24); }
	constexpr void g(u8 v) { m_rgba = (m_rgba & 0xff00ffffu) | (u32(v) << 16); }
	constexpr void b(u8 v) { m_rgba = (m_rgba & 0xffff00ffu) | (u32(v) << 8); }
	constexpr void a(u8 v) { m_rgba = (m_rgba & 0xffffff00u) | u32(v); }

	[[nodiscard]] constexpr auto rf() const -> f32 { return r() / 255.f; }
	[[nodiscard]] constexpr auto gf() const -> f32 { return g() / 255.f; }
	[[nodiscard]] constexpr auto bf() const -> f32 { return b() / 255.f; }
	[[nodiscard]] constexpr auto af() const -> f32 { return a() / 255.f; }

	// RGB

	[[nodiscard]] constexpr auto as_rgb() const -> Array<f32, 3>
	{
		return { rf(), gf(), bf() };
	}

	[[nodiscard]] constexpr auto as_rgba() const -> Array<f32, 4>
	{
		return { rf(), gf(), bf(), af() };
	}

	[[nodiscard]] constexpr auto as_rgb8() const -> Array<u8, 3>
	{
		return { r(), g(), b() };
	}

	[[nodiscard]] constexpr auto as_rgba8() const -> Array<u8, 4>
	{
		return { r(), g(), b(), a() };
	}

	// Linear RGB

	[[nodiscard]] auto as_linear_rgb() const -> Array<f32, 3>
	{
		return {
			srgb_to_linear(rf()),
			srgb_to_linear(gf()),
			srgb_to_linear(bf()),
		};
	}

	[[nodiscard]] auto as_linear_rgba() const -> Array<f32, 4>
	{
		return {
			srgb_to_linear(rf()),
			srgb_to_linear(gf()),
			srgb_to_linear(bf()),
			af(),
		};
	}

	[[nodiscard]] static auto from_linear_rgb(f32 r, f32 g, f32 b, u8 a = 0xff)
	    -> Color
	{
		return Color {
			quantize(linear_to_srgb(r)),
			quantize(linear_to_srgb(g)),
			quantize(linear_to_srgb(b)),
			a,
		};
	}

	// HSV

	[[nodiscard]] constexpr auto as_hsv() const -> Array<f32, 3>
	{
		f32 const r = rf();
		f32 const g = gf();
		f32 const b = bf();

		f32 const max = Math::max(r, Math::max(g, b));
		f32 const min = Math::min(r, Math::min(g, b));
		f32 const delta = max - min;

		f32 const h = rgb_hue(r, g, b, max, delta);
		f32 const s = max == 0.f ? 0.f : delta / max;

		return { h, s, max };
	}

	[[nodiscard]] static constexpr auto from_hsv(
	    f32 h, f32 s, f32 v, u8 a = 0xff) -> Color
	{
		h = wrap_hue(h);
		s = saturate01(s);
		v = saturate01(v);

		f32 const c = v * s;
		f32 const m = v - c;

		auto const rgb = hue_to_rgb(h, c);

		return Color {
			quantize(rgb[0] + m),
			quantize(rgb[1] + m),
			quantize(rgb[2] + m),
			a,
		};
	}

	// HSL

	[[nodiscard]] constexpr auto as_hsl() const -> Array<f32, 3>
	{
		f32 const r = rf();
		f32 const g = gf();
		f32 const b = bf();

		f32 const max = Math::max(r, Math::max(g, b));
		f32 const min = Math::min(r, Math::min(g, b));
		f32 const delta = max - min;

		f32 const l = (max + min) * 0.5f;
		f32 const h = rgb_hue(r, g, b, max, delta);

		f32 const d = 1.f - absf(2.f * l - 1.f);
		f32 const s = delta == 0.f || d <= 0.f ? 0.f : delta / d;

		return { h, s, l };
	}

	[[nodiscard]] static constexpr auto from_hsl(
	    f32 h, f32 s, f32 l, u8 a = 0xff) -> Color
	{
		h = wrap_hue(h);
		s = saturate01(s);
		l = saturate01(l);

		f32 const c = (1.f - absf(2.f * l - 1.f)) * s;
		f32 const m = l - c * 0.5f;

		auto const rgb = hue_to_rgb(h, c);

		return Color {
			quantize(rgb[0] + m),
			quantize(rgb[1] + m),
			quantize(rgb[2] + m),
			a,
		};
	}

	// OKLab

	[[nodiscard]] auto as_oklab() const -> Array<f32, 3>
	{
		auto const rgb = as_linear_rgb();

		f32 const r = rgb[0];
		f32 const g = rgb[1];
		f32 const b = rgb[2];

		f32 const l = Math::cbrt(
		    0.4122214708f * r + 0.5363325363f * g + 0.0514459929f * b);

		f32 const m = Math::cbrt(
		    0.2119034982f * r + 0.6806995451f * g + 0.1073969566f * b);

		f32 const s = Math::cbrt(
		    0.0883024619f * r + 0.2817188376f * g + 0.6299787005f * b);

		return {
			0.2104542553f * l + 0.7936177850f * m - 0.0040720468f * s,

			1.9779984951f * l - 2.4285922050f * m + 0.4505937099f * s,

			0.0259040371f * l + 0.7827717662f * m - 0.8086757660f * s,
		};
	}

	[[nodiscard]] static auto from_oklab(f32 L, f32 A, f32 B, u8 a = 0xff)
	    -> Color
	{
		L = saturate01(L);

		auto const rgb = oklab_to_linear_rgb(L, A, B);

		if (is_in_gamut(rgb))
			return from_linear_rgb(rgb[0], rgb[1], rgb[2], a);

		f32 const C = Math::hypot(A, B);

		if (!Math::isfinite(C) || C < 1e-6f)
			return from_oklch(L, 0.f, 0.f, a);

		f32 const H = Math::atan2(B, A) / Math::TauV<f32>;

		return from_oklch(L, C, H, a);
	}

	// OKLCH

	[[nodiscard]] auto as_oklch() const -> Array<f32, 3>
	{
		auto const lab = as_oklab();

		f32 const L = lab[0];
		f32 const A = lab[1];
		f32 const B = lab[2];

		f32 const C = Math::hypot(A, B);

		if (C < 1e-6f)
			return { L, 0.f, 0.f };

		f32 const H = wrap_hue(Math::atan2(B, A) / Math::TauV<f32>);

		return { L, C, H };
	}

	[[nodiscard]] static auto from_oklch(f32 L, f32 C, f32 H, u8 a = 0xff)
	    -> Color
	{
		L = saturate01(L);
		C = Math::isfinite(C) && C > 0.f ? C : 0.f;
		H = wrap_hue(H);

		if (L <= 0.f)
			return Color { u8(0), u8(0), u8(0), a };

		if (L >= 1.f)
			return Color { u8(255), u8(255), u8(255), a };

		C = Math::min(C, 0.5f);

		f32 const angle = H * Math::TauV<f32>;
		f32 const ca = Math::cos(angle);
		f32 const sa = Math::sin(angle);

		auto const rgb = oklab_to_linear_rgb(L, C * ca, C * sa);

		if (is_in_gamut(rgb))
			return from_linear_rgb(rgb[0], rgb[1], rgb[2], a);

		// Reduce chroma while preserving lightness and hue.

		f32 lo = 0.f;
		f32 hi = C;

		for (int i = 0; i < 24; ++i) {
			f32 const mid = (lo + hi) * 0.5f;

			auto const candidate = oklab_to_linear_rgb(L, mid * ca, mid * sa);

			if (is_in_gamut(candidate))
				lo = mid;
			else
				hi = mid;
		}

		auto const mapped = oklab_to_linear_rgb(L, lo * ca, lo * sa);

		return from_linear_rgb(mapped[0], mapped[1], mapped[2], a);
	}

	[[nodiscard]] static auto from_oklch_clipped(
	    f32 L, f32 C, f32 H, u8 a = 0xff) -> Color
	{
		L = saturate01(L);
		C = Math::isfinite(C) && C > 0.f ? C : 0.f;
		H = wrap_hue(H) * Math::TauV<f32>;

		auto const rgb
		    = oklab_to_linear_rgb(L, C * Math::cos(H), C * Math::sin(H));

		return from_linear_rgb(rgb[0], rgb[1], rgb[2], a);
	}

	// Gamut

	[[nodiscard]] static constexpr bool is_in_gamut(
	    f32 r, f32 g, f32 b) noexcept
	{
		constexpr f32 epsilon = 1e-6f;

		return r >= -epsilon && r <= 1.f + epsilon && g >= -epsilon
		    && g <= 1.f + epsilon && b >= -epsilon && b <= 1.f + epsilon;
	}

	[[nodiscard]] static constexpr bool is_in_gamut(
	    Array<f32, 3> const &rgb) noexcept
	{
		return is_in_gamut(rgb[0], rgb[1], rgb[2]);
	}

	[[nodiscard]] static bool is_oklab_in_gamut(f32 L, f32 A, f32 B)
	{
		return is_in_gamut(oklab_to_linear_rgb(L, A, B));
	}

	[[nodiscard]] static bool is_oklch_in_gamut(f32 L, f32 C, f32 H)
	{
		H = wrap_hue(H) * Math::TauV<f32>;

		return is_oklab_in_gamut(L, C * Math::cos(H), C * Math::sin(H));
	}

	// Alpha

	[[nodiscard]] constexpr bool is_opaque() const { return a() == 0xff; }

	[[nodiscard]] constexpr bool is_transparent() const { return a() == 0; }

	[[nodiscard]] constexpr bool is_translucent() const
	{
		return !is_opaque() && !is_transparent();
	}

	[[nodiscard]] constexpr auto with_alpha(u8 alpha) const -> Color
	{
		return Color { r(), g(), b(), alpha };
	}

	[[nodiscard]] constexpr auto with_alphaf(f32 alpha) const -> Color
	{
		return with_alpha(quantize(alpha));
	}

	[[nodiscard]] constexpr auto fade(f32 amount) const -> Color
	{
		return with_alphaf(af() * saturate01(amount));
	}

	[[nodiscard]] constexpr auto premultiply_alpha() const -> Color
	{
		return Color {
			quantize(rf() * af()),
			quantize(gf() * af()),
			quantize(bf() * af()),
			a(),
		};
	}

	[[nodiscard]] constexpr auto unpremultiply_alpha() const -> Color
	{
		if (a() == 0)
			return Color { u32(0) };

		return Color {
			quantize(rf() / af()),
			quantize(gf() / af()),
			quantize(bf() / af()),
			a(),
		};
	}

	// Color manipulation

	[[nodiscard]] auto lighten(f32 amount) const -> Color
	{
		auto const lch = as_oklch();

		return from_oklch(lch[0] + amount, lch[1], lch[2], a());
	}

	[[nodiscard]] auto darken(f32 amount) const -> Color
	{
		return lighten(-amount);
	}

	[[nodiscard]] auto saturate(f32 amount) const -> Color
	{
		auto const lch = as_oklch();

		return from_oklch(lch[0], lch[1] + amount, lch[2], a());
	}

	[[nodiscard]] auto desaturate(f32 amount) const -> Color
	{
		return saturate(-amount);
	}

	[[nodiscard]] auto rotate_hue(f32 amount) const -> Color
	{
		auto const lch = as_oklch();

		return from_oklch(lch[0], lch[1], lch[2] + amount, a());
	}

	[[nodiscard]] auto complement() const -> Color { return rotate_hue(0.5f); }

	[[nodiscard]] constexpr auto invert() const -> Color
	{
		return Color {
			u8(255 - r()),
			u8(255 - g()),
			u8(255 - b()),
			a(),
		};
	}

	[[nodiscard]] auto grayscale() const -> Color
	{
		f32 const y = luminance();

		return from_linear_rgb(y, y, y, a());
	}

	[[nodiscard]] auto grayscale_oklab() const -> Color
	{
		auto const lab = as_oklab();

		return from_oklab(lab[0], 0.f, 0.f, a());
	}

	// Interpolation

	[[nodiscard]] static constexpr auto lerp_rgb(Color x, Color y, f32 t)
	    -> Color
	{
		t = saturate01(t);

		return Color {
			mix(x.rf(), y.rf(), t),
			mix(x.gf(), y.gf(), t),
			mix(x.bf(), y.bf(), t),
			mix(x.af(), y.af(), t),
		};
	}

	[[nodiscard]] static auto lerp_linear(Color x, Color y, f32 t) -> Color
	{
		t = saturate01(t);

		if (t == 0.f)
			return x;

		if (t == 1.f)
			return y;

		auto const lhs = x.as_linear_rgb();
		auto const rhs = y.as_linear_rgb();

		return from_linear_rgb(mix(lhs[0], rhs[0], t), mix(lhs[1], rhs[1], t),
		    mix(lhs[2], rhs[2], t), quantize(mix(x.af(), y.af(), t)));
	}

	[[nodiscard]] static auto lerp_oklab(Color x, Color y, f32 t) -> Color
	{
		t = saturate01(t);

		if (t == 0.f)
			return x;

		if (t == 1.f)
			return y;

		auto const lhs = x.as_oklab();
		auto const rhs = y.as_oklab();

		return from_oklab(mix(lhs[0], rhs[0], t), mix(lhs[1], rhs[1], t),
		    mix(lhs[2], rhs[2], t), quantize(mix(x.af(), y.af(), t)));
	}

	[[nodiscard]] static auto lerp_oklch(Color x, Color y, f32 t) -> Color
	{
		t = saturate01(t);

		if (t == 0.f)
			return x;

		if (t == 1.f)
			return y;

		auto const lhs = x.as_oklch();
		auto const rhs = y.as_oklch();

		f32 h1 = lhs[2];
		f32 h2 = rhs[2];

		if (lhs[1] < 1e-6f)
			h1 = h2;

		if (rhs[1] < 1e-6f)
			h2 = h1;

		return from_oklch(mix(lhs[0], rhs[0], t), mix(lhs[1], rhs[1], t),
		    mix_hue(h1, h2, t), quantize(mix(x.af(), y.af(), t)));
	}

	[[nodiscard]] static constexpr auto lerp_hsv(Color x, Color y, f32 t)
	    -> Color
	{
		t = saturate01(t);

		if (t == 0.f)
			return x;

		if (t == 1.f)
			return y;

		auto const lhs = x.as_hsv();
		auto const rhs = y.as_hsv();

		f32 h1 = lhs[0];
		f32 h2 = rhs[0];

		if (lhs[1] == 0.f)
			h1 = h2;

		if (rhs[1] == 0.f)
			h2 = h1;

		return from_hsv(mix_hue(h1, h2, t), mix(lhs[1], rhs[1], t),
		    mix(lhs[2], rhs[2], t), quantize(mix(x.af(), y.af(), t)));
	}

	[[nodiscard]] static auto lerp(Color x, Color y, f32 t) -> Color
	{
		return lerp_oklab(x, y, t);
	}

	[[nodiscard]] auto lerp(Color other, f32 t) const -> Color
	{
		return lerp(*this, other, t);
	}

	// Alpha compositing

	[[nodiscard]] auto blend_over(Color background) const -> Color
	{
		if (is_opaque())
			return *this;

		if (is_transparent())
			return background;

		f32 const sa = af();
		f32 const da = background.af();
		f32 const dw = da * (1.f - sa);
		f32 const oa = sa + dw;

		if (oa <= 0.f)
			return Color { u32(0) };

		auto const src = as_linear_rgb();
		auto const dst = background.as_linear_rgb();

		return from_linear_rgb((src[0] * sa + dst[0] * dw) / oa,
		    (src[1] * sa + dst[1] * dw) / oa, (src[2] * sa + dst[2] * dw) / oa,
		    quantize(oa));
	}

	[[nodiscard]] constexpr auto blend_over_srgb(Color background) const
	    -> Color
	{
		if (is_opaque())
			return *this;

		if (is_transparent())
			return background;

		f32 const sa = af();
		f32 const da = background.af();
		f32 const dw = da * (1.f - sa);
		f32 const oa = sa + dw;

		if (oa <= 0.f)
			return Color { u32(0) };

		return Color {
			(rf() * sa + background.rf() * dw) / oa,
			(gf() * sa + background.gf() * dw) / oa,
			(bf() * sa + background.bf() * dw) / oa,
			oa,
		};
	}

	// Color analysis

	[[nodiscard]] auto luminance() const -> f32
	{
		auto const rgb = as_linear_rgb();

		return 0.2126f * rgb[0] + 0.7152f * rgb[1] + 0.0722f * rgb[2];
	}

	[[nodiscard]] auto lightness() const -> f32 { return as_oklab()[0]; }

	[[nodiscard]] auto chroma() const -> f32 { return as_oklch()[1]; }

	[[nodiscard]] auto hue() const -> f32 { return as_oklch()[2]; }

	[[nodiscard]] constexpr auto brightness() const -> f32
	{
		return Math::max(rf(), Math::max(gf(), bf()));
	}

	[[nodiscard]] auto contrast_ratio(Color other) const -> f32
	{
		f32 const l1 = luminance();
		f32 const l2 = other.luminance();

		return (Math::max(l1, l2) + 0.05f) / (Math::min(l1, l2) + 0.05f);
	}

	[[nodiscard]] bool is_dark() const { return luminance() < 0.1791287847f; }

	[[nodiscard]] bool is_light() const { return !is_dark(); }

	[[nodiscard]] constexpr bool is_grayscale() const
	{
		return r() == g() && g() == b();
	}

	[[nodiscard]] auto contrasting_color() const -> Color
	{
		return is_dark() ? white() : black();
	}

	[[nodiscard]] auto distance_squared(Color other) const -> f32
	{
		auto const lhs = as_oklab();
		auto const rhs = other.as_oklab();

		f32 const dL = lhs[0] - rhs[0];
		f32 const dA = lhs[1] - rhs[1];
		f32 const dB = lhs[2] - rhs[2];

		return dL * dL + dA * dA + dB * dB;
	}

	[[nodiscard]] auto distance(Color other) const -> f32
	{
		return Math::sqrt(distance_squared(other));
	}

	// Common colors

	[[nodiscard]] static constexpr auto transparent() -> Color
	{
		return Color { 0x00000000u };
	}

	[[nodiscard]] static constexpr auto black() -> Color
	{
		return Color { 0x000000ffu };
	}

	[[nodiscard]] static constexpr auto white() -> Color
	{
		return Color { 0xffffffffu };
	}

	[[nodiscard]] static constexpr auto red() -> Color
	{
		return Color { 0xff0000ffu };
	}

	[[nodiscard]] static constexpr auto green() -> Color
	{
		return Color { 0x00ff00ffu };
	}

	[[nodiscard]] static constexpr auto blue() -> Color
	{
		return Color { 0x0000ffffu };
	}

	[[nodiscard]] static constexpr auto cyan() -> Color
	{
		return Color { 0x00ffffffu };
	}

	[[nodiscard]] static constexpr auto magenta() -> Color
	{
		return Color { 0xff00ffffu };
	}

	[[nodiscard]] static constexpr auto yellow() -> Color
	{
		return Color { 0xffff00ffu };
	}

	[[nodiscard]] static constexpr auto gray() -> Color
	{
		return Color { 0x808080ffu };
	}

private:
	// Scalar utilities

	[[nodiscard]] static constexpr auto pack(u8 r, u8 g, u8 b, u8 a) noexcept
	    -> u32
	{
		return (u32(r) << 24) | (u32(g) << 16) | (u32(b) << 8) | u32(a);
	}

	[[nodiscard]] static constexpr auto absf(f32 x) noexcept -> f32
	{
		return x < 0.f ? -x : x;
	}

	[[nodiscard]] static constexpr auto saturate01(f32 x) noexcept -> f32
	{
		if (!(x > 0.f))
			return 0.f;

		return x >= 1.f ? 1.f : x;
	}

	[[nodiscard]] static constexpr auto quantize(f32 x) noexcept -> u8
	{
		return static_cast<u8>(saturate01(x) * 255.f + 0.5f);
	}

	[[nodiscard]] static constexpr auto mix(f32 x, f32 y, f32 t) noexcept -> f32
	{
		return x + (y - x) * t;
	}

	[[nodiscard]] static constexpr auto wrap_hue(f32 h) noexcept -> f32
	{
		// Binary32 values with magnitude >= 2^23 cannot contain fractional
		// components.
		if (!(h > -8388608.f && h < 8388608.f))
			return 0.f;

		h -= static_cast<f32>(static_cast<int>(h));

		if (h < 0.f)
			h += 1.f;

		return h >= 1.f ? 0.f : h;
	}

	[[nodiscard]] static constexpr auto mix_hue(f32 h1, f32 h2, f32 t) noexcept
	    -> f32
	{
		h1 = wrap_hue(h1);
		h2 = wrap_hue(h2);

		f32 d = h2 - h1;

		if (d > 0.5f)
			d -= 1.f;
		else if (d < -0.5f)
			d += 1.f;

		return wrap_hue(h1 + d * t);
	}

	// HSV/HSL utilities

	[[nodiscard]] static constexpr auto rgb_hue(
	    f32 r, f32 g, f32 b, f32 max, f32 delta) noexcept -> f32
	{
		if (delta == 0.f)
			return 0.f;

		f32 h;

		if (max == r)
			h = (g - b) / delta;
		else if (max == g)
			h = (b - r) / delta + 2.f;
		else
			h = (r - g) / delta + 4.f;

		return wrap_hue(h / 6.f);
	}

	[[nodiscard]] static constexpr auto hue_to_rgb(f32 h, f32 c) noexcept
	    -> Array<f32, 3>
	{
		h = wrap_hue(h) * 6.f;

		auto const i = static_cast<u32>(h);
		f32 const f = h - static_cast<f32>(i);

		f32 const x = c * ((i & 1u) ? 1.f - f : f);

		switch (i) {
		case 0:
			return { c, x, 0.f };
		case 1:
			return { x, c, 0.f };
		case 2:
			return { 0.f, c, x };
		case 3:
			return { 0.f, x, c };
		case 4:
			return { x, 0.f, c };
		default:
			return { c, 0.f, x };
		}
	}

	// sRGB transfer functions

	[[nodiscard]] static auto srgb_to_linear(f32 x) -> f32
	{
		return x <= 0.04045f ? x / 12.92f
		                     : Math::pow((x + 0.055f) / 1.055f, 2.4f);
	}

	[[nodiscard]] static auto linear_to_srgb(f32 x) -> f32
	{
		x = saturate01(x);

		return x <= 0.0031308f ? 12.92f * x
		                       : 1.055f * Math::pow(x, 1.f / 2.4f) - 0.055f;
	}

	// OKLab conversion

	[[nodiscard]] static constexpr auto oklab_to_linear_rgb(
	    f32 L, f32 A, f32 B) noexcept -> Array<f32, 3>
	{
		f32 l = L + 0.3963377774f * A + 0.2158037573f * B;
		f32 m = L - 0.1055613458f * A - 0.0638541728f * B;
		f32 s = L - 0.0894841775f * A - 1.2914855480f * B;

		l = l * l * l;
		m = m * m * m;
		s = s * s * s;

		return {
			+4.0767416621f * l - 3.3077115913f * m + 0.2309699292f * s,

			-1.2684380046f * l + 2.6097574011f * m - 0.3413193965f * s,

			-0.0041960863f * l - 0.7034186147f * m + 1.7076147010f * s,
		};
	}

	u32 m_rgba { 0x000000ffu };
};

constexpr auto format_display(Color color, auto &formatter, StringView spec)
    -> FormatResult
{
	auto const hex {
		color.is_opaque() ? format_fixed<9>("#{:06x}", color.as_u32() >> 8)
		                  : format_fixed<9>("#{:08x}", color.as_u32()),
	};
	return format_display(hex.view(), formatter, spec);
}

static_assert(sizeof(Color) == sizeof(u32));

static_assert(Color::red().as_u32() == 0xff0000ffu);
static_assert(Color::green().as_u32() == 0x00ff00ffu);
static_assert(Color::blue().as_u32() == 0x0000ffffu);
static_assert(Color::black().as_u32() == 0x000000ffu);
static_assert(Color::white().as_u32() == 0xffffffffu);

static_assert(Color { 1.f, 1.f, 1.f }.as_u32() == 0xffffffffu);
static_assert(Color { 0x12345678u }.as_argb() == 0x78123456u);
static_assert(Color { 0x12345678u }.as_bgra() == 0x56341278u);
static_assert(Color { 0x12345678u }.as_abgr() == 0x78563412u);

static_assert(Color::from_hsv(0.f, 1.f, 1.f) == Color::red());
static_assert(Color::from_hsl(0.f, 1.f, 0.5f) == Color::red());

} // namespace CL
