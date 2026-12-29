#include <gtest/gtest.h>

import CommonLib;

using namespace CL;

TEST(StringView, CastsCharacterSpansWithoutCopying)
{
	char bytes[] { 'a', '\0', 'b' };
	Span const span(bytes, 3);
	auto view = static_cast<StringView>(span);
	EXPECT_EQ(view.data(), bytes);
	EXPECT_EQ(view.size(), 3u);
	EXPECT_EQ(view.data()[2], 'b');

	Span<char const> const_span(bytes + 2, 1);
	EXPECT_EQ(static_cast<StringView>(const_span), "b");
	EXPECT_EQ(static_cast<StringView>(Span<char>()).size(), 0u);
}

TEST(StringBytes, BorrowsContentsFromStringsAndViews)
{
	String text("hello");
	auto bytes = text.as_bytes();
	static_assert(IsSameV<decltype(bytes), Span<char const>>);
	EXPECT_EQ(bytes.data(), text.data());
	EXPECT_EQ(bytes.size(), 5u);

	auto chunks = bytes.chunks_exact(2);
	EXPECT_EQ(static_cast<StringView>(chunks.next().unwrap()), "he");
	EXPECT_EQ(static_cast<StringView>(chunks.remainder()), "o");

	FixedString<8> fixed("abc");
	EXPECT_EQ(fixed.as_bytes().data(), fixed.data());
	EXPECT_EQ(fixed.as_bytes().size(), 3u);

	constexpr auto view_bytes = StringView("a\0b", 3).as_bytes();
	static_assert(view_bytes.size() == 3 && view_bytes[1] == '\0');
}

template<typename T>
concept Splittable = requires(T &&text) {
	static_cast<T &&>(text).split(',');
	static_cast<T &&>(text).split("::");
	static_cast<T &&>(text).lines();
};

static_assert(Splittable<String &>);
static_assert(Splittable<StringView>);
static_assert(!Splittable<String>);

TEST(Strings, SplitBorrowsAndPreservesEmptyFields)
{
	String text("::first::::last::");
	auto fields = text.split("::").collect<ArrayList>();
	ASSERT_EQ(fields.size(), 5u);
	EXPECT_TRUE(fields[0].is_empty());
	EXPECT_EQ(fields[1], "first");
	EXPECT_EQ(fields[1].data(), text.data() + 2);
	EXPECT_TRUE(fields[2].is_empty());
	EXPECT_EQ(fields[3], "last");
	EXPECT_TRUE(fields[4].is_empty());

	auto single = StringView("a,,").split(',').collect<ArrayList>();
	ASSERT_EQ(single.size(), 3u);
	EXPECT_EQ(single[0], "a");
	EXPECT_TRUE(single[1].is_empty());
	EXPECT_TRUE(single[2].is_empty());

	auto empty = StringView("").split(',').collect<ArrayList>();
	ASSERT_EQ(empty.size(), 1u);
	EXPECT_TRUE(empty[0].is_empty());

	auto unicode = StringView("aébé").split("é").collect<ArrayList>();
	ASSERT_EQ(unicode.size(), 3u);
	EXPECT_EQ(unicode[0], "a");
	EXPECT_EQ(unicode[1], "b");
	EXPECT_TRUE(unicode[2].is_empty());
}

TEST(Strings, SplitEmptySeparatorUsesUtf8RuneBoundaries)
{
	constexpr auto splits_runes = [] {
		auto split = StringView("aé🙂").split("");
		auto const first = split.next();
		auto const ascii = split.next();
		auto const accented = split.next();
		auto const emoji = split.next();
		auto const last = split.next();
		return first && first->is_empty() && ascii && *ascii == "a" && accented
		    && *accented == "é" && emoji && *emoji == "🙂" && last
		    && last->is_empty() && !split.next();
	};
	static_assert(splits_runes());
}

TEST(Strings, LinesHandleLfAndCrlf)
{
	String text("first\r\n\nsecond\rlast\n");
	auto lines = text.lines().collect<ArrayList>();
	ASSERT_EQ(lines.size(), 3u);
	EXPECT_EQ(lines[0], "first");
	EXPECT_EQ(lines[0].data(), text.data());
	EXPECT_TRUE(lines[1].is_empty());
	EXPECT_EQ(lines[2], "second\rlast");
	EXPECT_TRUE(StringView("").lines().next().is_none());

	auto final_cr = StringView("last\r").lines();
	EXPECT_EQ(*final_cr.next(), "last\r");
	EXPECT_TRUE(final_cr.next().is_none());

	auto blank = StringView("\r\n").lines();
	auto const line = blank.next();
	ASSERT_TRUE(line.is_some());
	EXPECT_TRUE(line->is_empty());
	EXPECT_TRUE(blank.next().is_none());
}

TEST(Strings, StringViewConstructionAndSearch)
{
	StringView empty;
	EXPECT_TRUE(empty.is_empty());
	EXPECT_EQ(empty.size(), 0u);

	StringView text { "hello world" };
	EXPECT_FALSE(text.is_empty());
	EXPECT_EQ(text.size(), 11u);
	EXPECT_EQ(text.data()[0], 'h');
	EXPECT_TRUE(text.starts_with(StringView("he")));
	EXPECT_TRUE(text.ends_with(StringView("ld")));
	EXPECT_TRUE(text.contains(StringView("lo wo")));
	EXPECT_EQ(text.find(StringView("world")), 6u);
	EXPECT_EQ(text.find(StringView("missing")), StringView::npos);
	EXPECT_EQ(text.find(StringView("")), 0u);
	EXPECT_EQ(text.substring(6), StringView("world"));
	EXPECT_EQ(text.substring(6, 3), StringView("wor"));
	EXPECT_EQ(text.substring(99), StringView(""));
	EXPECT_EQ(text, StringView("hello world"));
	EXPECT_NE(text, StringView("hello"));
}

TEST(Strings, CStringComparison)
{
	constexpr StringView text { "csv" };
	static_assert(text == "csv");
	static_assert("csv" == text);
	static_assert(text != "cs");
	static_assert("csvx" != text);
	static_assert(text < "csvx");
	static_assert("cs" < text);
	static_assert(StringView { } == "");

	char const *pointer { "csv" };
	EXPECT_TRUE(text == pointer);
	EXPECT_TRUE(pointer == text);
	EXPECT_TRUE(text <= pointer);
	EXPECT_TRUE(pointer >= text);

	char const bytes[] { 'c', 's', 'v', 'x' };
	EXPECT_TRUE(StringView(bytes, 3) == pointer);
	EXPECT_FALSE(StringView("a\0b", 3) == "a");
	EXPECT_TRUE(String("csv") == pointer);
	EXPECT_TRUE(pointer == FixedString<8>("csv"));
}

TEST(Strings, StringViewUtf8Iteration)
{
	StringView text {
		"a\xC3\xA9"
		"b",
	};
	auto bytes { text.iter_bytes() };
	ASSERT_TRUE(bytes.next());
	EXPECT_EQ(*bytes.next_back(), 'b');

	auto runes { text.iter() };
	ASSERT_TRUE(runes.next());
	EXPECT_EQ(static_cast<u32>(*runes.next()), 0xe9u);
	EXPECT_EQ(static_cast<u32>(*runes.next()), static_cast<u32>('b'));
	EXPECT_FALSE(runes.next());

	auto reverse { text.iter() };
	ASSERT_TRUE(reverse.next_back());
	EXPECT_EQ(static_cast<u32>(*reverse.next_back()), 0xe9u);
	EXPECT_EQ(static_cast<u32>(*reverse.next_back()), static_cast<u32>('a'));
	EXPECT_FALSE(reverse.next_back());
}

TEST(Strings, StringConstructionMutationAndViews)
{
	String empty;
	EXPECT_EQ(empty.size(), 0u);
	EXPECT_EQ(empty.c_str()[0], '\0');

	String text { "hello" };
	EXPECT_EQ(text.size(), 5u);
	EXPECT_EQ(text.capacity() >= text.size(), true);
	EXPECT_EQ(text[1], 'e');
	EXPECT_EQ(text.view(), StringView("hello"));

	String copy { text };
	EXPECT_EQ(copy, StringView("hello"));
	String moved { std::move(copy) };
	EXPECT_EQ(moved, StringView("hello"));

	text.append('!');
	EXPECT_EQ(text, StringView("hello!"));
	text.append(StringView(" world"));
	EXPECT_EQ(text, StringView("hello! world"));
	text += '?';
	text += StringView(" yes");
	EXPECT_EQ(text, StringView("hello! world? yes"));
	EXPECT_EQ(text.substring(7), StringView("world? yes"));
	auto span { text.span(1, 4) };
	EXPECT_EQ(span.size(), 4u);
	EXPECT_EQ(span[0], 'e');
	EXPECT_EQ(span[3], 'o');

	auto bytes { text.iter_bytes().collect<ArrayList>() };
	ASSERT_EQ(bytes.size(), text.size());
	EXPECT_EQ(bytes[0], 'h');

	usize rune_count { 0 };
	text.iter().for_each([&](Rune) { ++rune_count; });
	EXPECT_EQ(rune_count, text.size());

	text.clear();
	EXPECT_EQ(text.size(), 0u);
	EXPECT_EQ(text.c_str()[0], '\0');
}

TEST(Strings, FixedStringTruncationAndAppend)
{
	FixedString<5> text;
	EXPECT_EQ(text.capacity(), 5u);
	EXPECT_EQ(text.size(), 0u);
	EXPECT_EQ(text.c_str()[0], '\0');

	text = FixedString<5>("hello world");
	EXPECT_EQ(text.size(), 5u);
	EXPECT_EQ(text, StringView("hello"));
	EXPECT_EQ(text[4], 'o');

	text.append('!');
	EXPECT_EQ(text, StringView("hello"));
	text.append(StringView(" world"));
	EXPECT_EQ(text, StringView("hello"));

	text.clear();
	EXPECT_TRUE(text.is_empty());
	text += 'a';
	text += StringView("bcdefg");
	EXPECT_EQ(text, StringView("abcde"));
	EXPECT_EQ(text.substring(1, 2), StringView("bc"));
	auto fixed_span { text.span(2, 3) };
	EXPECT_EQ(fixed_span.size(), 3u);
	EXPECT_EQ(fixed_span[0], 'c');
	EXPECT_EQ(fixed_span[2], 'e');
	EXPECT_EQ(text.view(), StringView("abcde"));

	FixedString<5> copy { text };
	EXPECT_EQ(copy, StringView("abcde"));
	FixedString<5> moved { std::move(copy) };
	EXPECT_EQ(moved, StringView("abcde"));
	EXPECT_EQ(copy.size(), 5u);
}
