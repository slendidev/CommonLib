#include <gtest/gtest.h>

import CommonLib;

using namespace CL;

namespace {
struct CustomValue { };

auto format_display(CustomValue const &, Formatter &out, StringView spec)
    -> FormatResult
{
	return out.emit(spec);
}

auto format_debug(CustomValue const &, Formatter &out, StringView spec)
    -> FormatResult
{
	return format_to(out.writer(), "debug({})", spec);
}
}

TEST(Formatting, RawCustomSpecifiers)
{
	EXPECT_EQ(CL::format("{:csv;mode=wide}", CustomValue { }).view(),
	    StringView("csv;mode=wide"));
	EXPECT_EQ(CL::format("{:csv;mode=wide?}", CustomValue { }).view(),
	    StringView("debug(csv;mode=wide)"));
	EXPECT_EQ(CL::format("{}", CustomValue { }).view(), StringView(""));
	EXPECT_EQ(
	    CL::format("{:?}", CustomValue { }).view(), StringView("debug()"));
}

TEST(Formatting, BuiltinSpecifiers)
{
	EXPECT_EQ(CL::format("{:#08x}", 42).view(), StringView("0x00002a"));
	EXPECT_EQ(
	    CL::format("{:*^6.2}", String("hello")).view(), StringView("**he**"));
	EXPECT_EQ(
	    CL::format("{:>6?}", StringView("a")).view(), StringView("   \"a\""));
	EXPECT_TRUE(CL::try_format("{:csv}", 42).is_err());
	EXPECT_TRUE(CL::try_format("{:csv}", StringView("hello")).is_err());
}

TEST(Formatting, LargeFixedPrecision)
{
	char expected[700];
	auto converted { CL::to_chars(
		expected, sizeof(expected), 1e308, FloatNotation::Fixed, 300) };
	ASSERT_TRUE(converted.is_ok());
	ASSERT_EQ(converted.unwrap(), 610u);

	FixedStringWriter<610> writer;
	ASSERT_TRUE(format_to(writer, "{:.300}", 1e308).is_ok());
	EXPECT_EQ(writer.view(), StringView(expected, converted.unwrap()));
}

TEST(Formatting, StringWriterAppendsItsOwnView)
{
	StringWriter writer;
	ASSERT_TRUE(writer.write(Span<char const> { "abcdefgh", 8 }).is_ok());

	auto view { writer.view() };
	auto appended { writer.write(Span<char const> { view.data() + 2, 6 }) };
	ASSERT_TRUE(appended.is_ok());
	EXPECT_EQ(appended.unwrap(), 6u);
	EXPECT_EQ(writer.view(), StringView("abcdefghcdefgh"));
}

namespace {
struct AlignedValue { };
auto format_display(AlignedValue const &, Formatter &out, StringView spec)
    -> FormatResult
{
	Formatter::Alignment alignment;
	usize pos { };
	Formatter::parse_alignment(spec, pos, alignment);
	if (!Formatter::parse_width(spec, pos, alignment))
		return out.invalid();
	StringView mode(
	    spec.data() ? spec.data() + pos : nullptr, spec.size() - pos);
	if (mode != StringView("csv"))
		return out.invalid();
	return out.field("3,5", alignment);
}
}

TEST(Formatting, SharedAlignment)
{
	EXPECT_EQ(CL::format("{:*^7csv}", AlignedValue { }).view(),
	    StringView("**3,5**"));
	EXPECT_EQ(CL::format("{:>6}", 42).view(), StringView("    42"));
	EXPECT_EQ(
	    CL::format("{:_<6}", StringView("ab")).view(), StringView("ab____"));
	EXPECT_TRUE(
	    CL::try_format("{:>999999999999999999999999csv}", AlignedValue { })
	        .is_err());
}

TEST(Formatting, TypedErrors)
{
	auto invalid { try_format("{") };
	ASSERT_TRUE(invalid.is_err());
	EXPECT_TRUE(invalid.unwrap_err().is<ErrorsV::InvalidFormat>());

	auto missing { try_format("{}") };
	ASSERT_TRUE(missing.is_err());
	EXPECT_TRUE(missing.unwrap_err().is<ErrorsV::MissingFormatArgument>());

	auto unsupported { try_format("{:q}", 42) };
	ASSERT_TRUE(unsupported.is_err());
	EXPECT_TRUE(unsupported.unwrap_err().is<ErrorsV::UnsupportedFormat>());

	struct StalledWriter {
		auto write(Span<char const>) -> Result<usize, Errors>
		{
			return Result<usize, Errors>::Ok(0);
		}

		auto flush() -> Result<void, Errors>
		{
			return Result<void, Errors>::Ok();
		}
	};

	StalledWriter writer;
	auto stalled { format_to(writer, "{}", 42) };
	ASSERT_TRUE(stalled.is_err());
	EXPECT_TRUE(stalled.unwrap_err().is<ErrorsV::WriteNoProgress>());
}

TEST(Formatting, ReplacementFields)
{
	EXPECT_EQ(CL::format("{{é}} {} – {}", "volume", 100).view(),
	    StringView("{é} volume – 100"));

	EXPECT_EQ(CL::format("{{{1}}} {0} {1}", "left", "right").view(),
	    StringView("{right} left right"));
	EXPECT_EQ(CL::format("{answer_1:#06x} {0}", CL::arg("answer_1", 42)).view(),
	    StringView("0x002a 42"));
	EXPECT_EQ(CL::format("{_name} {}", CL::arg("_name", "Ada")).view(),
	    StringView("Ada Ada"));
	EXPECT_EQ(
	    CL::format("{value:csv;mode=wide}", CL::arg("value", CustomValue { }))
	        .view(),
	    StringView("csv;mode=wide"));

	for (auto pattern : { "{} {0}", "{0} {}", "{1name}", "{bad-name}", "{name",
	         "{name:{width}" }) {
		auto result { try_format(pattern, 42) };
		ASSERT_TRUE(result.is_err());
		EXPECT_TRUE(result.unwrap_err().is<ErrorsV::InvalidFormat>());
	}

	auto missing { try_format("{missing}", CL::arg("value", 42)) };
	ASSERT_TRUE(missing.is_err());
	EXPECT_TRUE(missing.unwrap_err().is<ErrorsV::MissingFormatArgument>());
}

TEST(Formatting, ColorDisplay)
{
	static_assert(
	    CL::format_fixed<9>("{}", Color { 0x000aff80u }) == "#000aff80");

	EXPECT_EQ(CL::format("{}", Color { 0x000affffu }).view(), "#000aff");
	EXPECT_EQ(CL::format("{}", Color<>::transparent()).view(), "#00000000");
	EXPECT_EQ(CL::format("{:>9}", Color<>::white()).view(), "  #ffffff");

	auto invalid { CL::try_format("{:x}", Color<>::white()) };
	ASSERT_TRUE(invalid.is_err());
	EXPECT_TRUE(invalid.unwrap_err().is<ErrorsV::InvalidFormat>());
}

TEST(Formatting, DisplayCustomization)
{
	EXPECT_EQ(CL::format("{:>16}", ErrorsV::InvalidIndex { }).view(),
	    StringView("   Invalid index"));

	Errors error { ErrorsV::OutOfMemory { } };
	EXPECT_EQ(CL::format("{}", error).view(), StringView("Out of memory"));
	EXPECT_EQ(
	    CL::format("{:.2}", FixedString<8>("abc")).view(), StringView("ab"));
	EXPECT_EQ(CL::format("{:.2?}", FixedString<8>("abc")).view(),
	    StringView("\"ab\""));

	auto erased { ErasedError::from(error) };
	EXPECT_EQ(CL::format("{}", erased).view(), StringView("Out of memory"));
}

TEST(Formatting, FixedStringDestination)
{
	FixedStringWriter<5> writer;
	auto formatted { format_to(writer, "{}:{}", "ab", 42) };
	ASSERT_TRUE(formatted.is_ok());
	EXPECT_EQ(writer.view(), StringView("ab:42"));
	EXPECT_EQ(writer.to_string().view(), StringView("ab:42"));

	auto overflow { writer.write(Span<char const> { "!", 1 }) };
	ASSERT_TRUE(overflow.is_err());
	EXPECT_TRUE(overflow.unwrap_err().is<ErrorsV::WriteBufferFull>());
	EXPECT_EQ(writer.view(), StringView("ab:42"));

	FixedStringWriter<2> binary;
	char bytes[] { 'a', '\0' };
	ASSERT_TRUE(
	    binary.write(Span<char const> { bytes, sizeof(bytes) }).is_ok());
	EXPECT_EQ(binary.view(), StringView(bytes, sizeof(bytes)));
}

TEST(Formatting, ConstantEvaluation)
{
	constexpr auto text { CL::format_fixed<32>(
		"{{{name:#06x}}} {0:^5?}", 'x', CL::arg("name", 42)) };
	static_assert(text.view() == "{0x002a}  'x' ");

	constexpr auto overflow { [] {
		FixedStringWriter<2> writer;
		return format_to(writer, "{}", 123);
	}() };
	static_assert(overflow.is_err());
	static_assert(overflow.unwrap_err().is<ErrorsV::WriteBufferFull>());

	static_assert([] {
		String text { CL::format("{}", "prefix") };
		text += StringView { "-suffix" };
		text += '!';

		auto copy { text };
		text.clear();

		return text.is_empty() && copy.view() == "prefix-suffix!";
	}());

	EXPECT_EQ(text.view(), StringView("{0x002a}  'x' "));
}
