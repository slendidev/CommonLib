#include <gtest/gtest.h>

import CommonLib;

using namespace CL;

TEST(CharConv, IntegerConversion)
{
	char buffer[80];
	auto encoded { CL::to_chars(buffer, sizeof(buffer), -255, 16, true) };
	ASSERT_TRUE(encoded.is_ok());
	EXPECT_EQ(StringView(buffer, encoded.unwrap()), StringView("-FF"));

	auto decoded { CL::from_chars_partial<int>(StringView("-FF!"), 16) };
	ASSERT_TRUE(decoded.is_ok());
	EXPECT_EQ(decoded.unwrap().value, -255);
	EXPECT_EQ(decoded.unwrap().consumed, 3u);

	EXPECT_TRUE(CL::from_chars<u8>(StringView("256")).is_err());
	EXPECT_TRUE(CL::from_chars<i8>(StringView("-129")).is_err());
	EXPECT_EQ(CL::from_chars<i8>(StringView("-128")).unwrap(), -128);
	EXPECT_TRUE(CL::from_chars<unsigned>(StringView("-1")).is_err());

	EXPECT_TRUE(CL::to_chars(buffer, 1, 42).is_err());
	EXPECT_TRUE(CL::to_chars(buffer, sizeof(buffer), 42, 1).is_err());
}

TEST(CharConv, IntegerValueSupportsScalarFallback)
{
	static_assert(
	    IsSameV<decltype(CL::from_chars<u8>("FF", 16).unwrap_or(0)), u8>);
	EXPECT_EQ(CL::from_chars<u8>("FF", 16).unwrap_or(0), 255);
	EXPECT_EQ(CL::from_chars<u8>("100", 16).unwrap_or(0), 0);
	EXPECT_EQ(CL::from_chars<u8>("zz", 16).unwrap_or(0), 0);
	EXPECT_EQ(CL::from_chars<u8>("A!", 16).unwrap_or(0), 10);
}

TEST(CharConv, FloatingConversion)
{
	char buffer[400];
	auto check { [&](double value, FloatNotation notation, int precision,
		             char const *expected) {
		auto result { CL::to_chars(
			buffer, sizeof(buffer), value, notation, precision) };
		ASSERT_TRUE(result.is_ok());
		EXPECT_EQ(StringView(buffer, result.unwrap()), StringView(expected));
	} };

	check(0.1, FloatNotation::Shortest, -1, "0.1");
	check(-0.0, FloatNotation::Shortest, -1, "-0");
	check(0x1p-1074, FloatNotation::Shortest, -1, "5e-324");
	check(0x1.fffffffffffffp1023, FloatNotation::Shortest, -1,
	    "1.7976931348623157e+308");

	check(2.5, FloatNotation::Fixed, 0, "2");
	check(3.5, FloatNotation::Fixed, 0, "4");
	check(9.999, FloatNotation::Scientific, 2, "1.00e+01");
	check(0.125, FloatNotation::Fixed, 2, "0.12");

	EXPECT_TRUE(CL::to_chars(buffer, 1, 0.1).is_err());
}
