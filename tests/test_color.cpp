#include <gtest/gtest.h>

import CommonLib;

using namespace CL;

using LinearColor = Color<Colors::linear_rgb<float>>;

static_assert(sizeof(Color<Colors::rgba8>) == sizeof(u32));
static_assert(LinearColor::from_linear_rgb(2.f, -0.125f, 0.000125f).r() == 2.f);

static_assert(Math::wrap_turns(-1.25f) == 0.75f);
static_assert(Math::wrap_turns(-16777216.125) == 0.875);
static_assert(Math::wrap_turns(4503599627370495.5) == 0.5);
static_assert(Math::wrap_turns(4503599627370496.0) == 0.0);
static_assert(Math::lerp_turns(0.875, 0.25, 0.5) == 0.0625);

template<typename Storage> constexpr bool stores_representation(Storage storage)
{
	return Color { storage }.representation() == storage;
}

static_assert(stores_representation(Colors::rgba8 { 0x12345678u }));
static_assert(
    stores_representation(Colors::srgb<float> { 0.25f, 0.5f, 0.75f }));
static_assert(
    stores_representation(Colors::linear_rgb<float> { 2.f, -0.5f, 0.75f }));
static_assert(stores_representation(Colors::hsv<float> { 0.25f, 0.5f, 0.75f }));
static_assert(stores_representation(Colors::hsl<float> { 0.25f, 0.5f, 0.75f }));
static_assert(
    stores_representation(Colors::oklab<float> { 0.25f, -0.5f, 0.75f }));
static_assert(
    stores_representation(Colors::oklch<float> { 0.25f, 0.5f, 0.75f }));
static_assert(stores_representation(Colors::xyz<double> { 0.25, 1.5, 0.75 }));

TEST(ColorRepresentation, KeepsExtendedRangeThroughOperations)
{
	constexpr auto foreground
	    = LinearColor::from_linear_rgb(3.f, -0.25f, 0.000125f, 0.5f);
	constexpr auto background
	    = LinearColor::from_linear_rgb(1.f, -0.125f, 0.000375f);
	constexpr auto mixed
	    = LinearColor::lerp_linear(foreground, background, 0.5f);
	constexpr auto result = mixed.with_alpha(0.5f).blend_over(background);

	EXPECT_FLOAT_EQ(result.r(), 1.5f);
	EXPECT_FLOAT_EQ(result.g(), -0.15625f);
	EXPECT_FLOAT_EQ(result.b(), 0.0003125f);
	EXPECT_FLOAT_EQ(result.a(), 1.f);
	EXPECT_EQ(result.to_rgba8().as_u32(), 0xff0001ffu);
}

TEST(ColorRepresentation, OklabRoundTripPreservesExtendedRange)
{
	auto const original
	    = LinearColor::from_linear_rgb(2.f, -0.125f, 0.000125f, 0.375f);
	auto const lab = original.as_oklab();
	auto const result
	    = LinearColor::from_oklab(lab[0], lab[1], lab[2], original.a());

	EXPECT_NEAR(result.r(), original.r(), 0.00001f);
	EXPECT_NEAR(result.g(), original.g(), 0.00001f);
	EXPECT_NEAR(result.b(), original.b(), 0.00001f);
	EXPECT_FLOAT_EQ(result.a(), original.a());
}

TEST(ColorRepresentation, PackedBoundaryPreservesExistingColors)
{
	Color<> const packed { 0x317fa911u };
	auto const unpacked = LinearColor { packed };

	EXPECT_EQ(unpacked.to_rgba8(), packed);
}

template<typename Storage> void check_shared_operations(float tolerance)
{
	using StoredColor = Color<Storage>;
	auto const first = StoredColor::from_linear_rgb(0.35f, 0.1f, 0.2f);
	auto const second = StoredColor::from_linear_rgb(0.15f, 0.4f, 0.25f);
	auto const mixed = StoredColor::lerp_linear(first, second, 0.5f);
	auto const result = mixed.with_alphaf(0.5f).blend_over(second);
	auto const rgb = result.as_linear_rgb();

	EXPECT_NEAR(rgb[0], 0.2f, tolerance);
	EXPECT_NEAR(rgb[1], 0.325f, tolerance);
	EXPECT_NEAR(rgb[2], 0.2375f, tolerance);
	EXPECT_FLOAT_EQ(result.af(), 1.f);
	EXPECT_NEAR(
	    result.lighten(0.1f).lightness(), result.lightness() + 0.1f, tolerance);
}

TEST(ColorRepresentation, SharesOperationsAcrossStorageTypes)
{
	check_shared_operations<Colors::rgba8>(0.005f);
	check_shared_operations<Colors::srgb<float>>(0.00001f);
	check_shared_operations<Colors::linear_rgb<float>>(0.00001f);
	check_shared_operations<Colors::hsv<float>>(0.00001f);
	check_shared_operations<Colors::hsl<float>>(0.00001f);
	check_shared_operations<Colors::oklab<float>>(0.00001f);
	check_shared_operations<Colors::oklch<float>>(0.00001f);
	check_shared_operations<Colors::xyz<float>>(0.00001f);
}

TEST(ColorRepresentation, SharesOperationsWithDoubleChannels)
{
	check_shared_operations<Colors::srgb<double>>(0.00001f);
	check_shared_operations<Colors::linear_rgb<double>>(0.00001f);
	check_shared_operations<Colors::hsv<double>>(0.00001f);
	check_shared_operations<Colors::hsl<double>>(0.00001f);
	check_shared_operations<Colors::oklab<double>>(0.00001f);
	check_shared_operations<Colors::oklch<double>>(0.00001f);
	check_shared_operations<Colors::xyz<double>>(0.00001f);
}

TEST(ColorRepresentation, PreservesPrecisionBeyondFloat)
{
	using LinearDouble = Color<Colors::linear_rgb<double>>;
	constexpr double step = 0x1p-32;
	constexpr auto a = LinearDouble::from_linear_rgb(1.0, -0.5, 0.25, 0.5);
	constexpr auto b
	    = LinearDouble::from_linear_rgb(1.0 + step, -0.5, 0.25, 0.5 + step);
	constexpr auto mixed = LinearDouble::lerp_linear(a, b, 0.5);
	static_assert(mixed.r() == 1.0 + step / 2.0);
	static_assert(mixed.af() == 0.5 + step / 2.0);

	using LchDouble = Color<Colors::oklch<double>>;
	constexpr double hue = 0.75 + step;
	auto const lch = LchDouble::from_oklch(0.5, 0.05, 8388608.0 + 0.75);
	EXPECT_DOUBLE_EQ(lch.rotate_hue(step).hue(), 0.75 + step);
	EXPECT_DOUBLE_EQ(LchDouble::from_oklch(0.5, 0.05, hue).hue(), hue);
}

TEST(ColorRepresentation, ConvertsBetweenExtendedRangeStorageTypes)
{
	auto const original
	    = LinearColor::from_linear_rgb(2.f, -0.125f, 0.000125f, 0.375f);
	Color<Colors::oklab<float>> const lab { original };
	Color<Colors::xyz<float>> const xyz { lab };
	Color<Colors::srgb<float>> const srgb { xyz };
	LinearColor const result { srgb };

	EXPECT_NEAR(result.r(), original.r(), 0.00001f);
	EXPECT_NEAR(result.g(), original.g(), 0.00001f);
	EXPECT_NEAR(result.b(), original.b(), 0.00001f);
	EXPECT_FLOAT_EQ(result.a(), original.a());
}
