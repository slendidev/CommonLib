#include <gtest/gtest.h>

import CommonLib;

using namespace CL;

TEST(IteratorTakeSkip, TakeLimitsOutputAndHandlesBoundaries)
{
	EXPECT_TRUE(range(2, 8).take(3).eq(range(2, 5)));
	EXPECT_TRUE(range(2, 5).take(8).eq(range(2, 5)));
	EXPECT_TRUE(range(2, 5).take(0).eq(range(0)));
	EXPECT_TRUE(range(0).take(3).eq(range(0)));
}

TEST(IteratorTakeSkip, SkipDropsPrefixAndHandlesBoundaries)
{
	EXPECT_TRUE(range(2, 8).skip(3).eq(range(5, 8)));
	EXPECT_TRUE(range(2, 5).skip(0).eq(range(2, 5)));
	EXPECT_TRUE(range(2, 5).skip(3).eq(range(0)));
	EXPECT_TRUE(range(2, 5).skip(8).eq(range(0)));
}

TEST(IteratorTakeSkip, AdaptersAreLazyAndCompose)
{
	int visited { 0 };
	auto iter { range(1, 10)
		    .map([&](int value) {
		        ++visited;
		        return value * 2;
		    })
		    .skip(2)
		    .take(2) };
	EXPECT_EQ(visited, 0);
	EXPECT_EQ(iter.next().unwrap(), 6);
	EXPECT_EQ(visited, 3);
	EXPECT_EQ(iter.next().unwrap(), 8);
	EXPECT_FALSE(iter.next());
	EXPECT_EQ(visited, 4);
}

TEST(IteratorTakeSkip, TakeOneReturnsNextOrNone)
{
	EXPECT_EQ(range(4, 9).skip(2).take_one().unwrap(), 6);
	EXPECT_FALSE(range(0).take_one());
	EXPECT_FALSE(range(3).take(0).take_one());
}

TEST(IteratorTakeSkip, AdaptersPreserveReferences)
{
	int values[] { 10, 20, 30, 40 };
	auto item { borrow_iter(values, values + 4).skip(1).take(2).take_one() };
	ASSERT_TRUE(item);
	*item = 25;
	EXPECT_EQ(values[1], 25);
	EXPECT_EQ(values[2], 30);
}

TEST(IteratorNextChunk, ReturnsCommonLibArraysAndAdvancesOnlyAsNeeded)
{
	auto iter = StringView("lorem").iter_bytes();
	auto empty = iter.next_chunk<0>();
	ASSERT_TRUE(empty.is_ok());
	static_assert(SameAs<decltype(empty.unwrap()), Array<char const &, 0> &>);
	EXPECT_EQ(empty.unwrap().size(), 0u);

	auto first = iter.next_chunk<2>();
	ASSERT_TRUE(first.is_ok());
	EXPECT_EQ(first.unwrap()[0], 'l');
	EXPECT_EQ(first.unwrap()[1], 'o');

	auto second = iter.next_chunk<3>();
	ASSERT_TRUE(second.is_ok());
	EXPECT_EQ(second.unwrap()[0], 'r');
	EXPECT_EQ(second.unwrap()[1], 'e');
	EXPECT_EQ(second.unwrap()[2], 'm');

	auto exhausted = iter.next_chunk<4>();
	ASSERT_TRUE(exhausted.is_err());
	EXPECT_EQ(exhausted.unwrap_err().size(), 0u);
	EXPECT_TRUE(exhausted.unwrap_err().next().is_none());
}

TEST(IteratorNextChunk, ReturnsConsumedItemsWhenTheChunkIsShort)
{
	auto iter = range(1, 4);
	auto result = iter.next_chunk<4>();
	static_assert(SameAs<decltype(result.unwrap()), Array<int, 4> &>);
	ASSERT_TRUE(result.is_err());

	auto &remaining = result.unwrap_err();
	EXPECT_EQ(remaining.size(), 3u);
	EXPECT_EQ(remaining.next().unwrap(), 1);
	EXPECT_EQ(remaining.next_back().unwrap(), 3);
	EXPECT_EQ(remaining.next().unwrap(), 2);
	EXPECT_TRUE(remaining.next().is_none());
	EXPECT_TRUE(iter.next().is_none());
}

TEST(IteratorNextChunk, PreservesMutableReferencesAndMovesOwnedItems)
{
	int values[] { 10, 20, 30 };
	auto refs = borrow_iter(values, values + 3);
	auto full = refs.next_chunk<2>();
	ASSERT_TRUE(full.is_ok());
	full.unwrap()[0] = 15;
	EXPECT_EQ(values[0], 15);

	auto short_chunk = refs.next_chunk<2>();
	ASSERT_TRUE(short_chunk.is_err());
	short_chunk.unwrap_err().next().unwrap() = 35;
	EXPECT_EQ(values[2], 35);

	struct Item {
		int value;
		explicit Item(int value)
		    : value(value)
		{
		}
		Item(Item &&) = default;
	};

	auto items = range(1, 4).map([](int value) { return Item(value); });
	auto owned = items.next_chunk<2>();
	ASSERT_TRUE(owned.is_ok());
	EXPECT_EQ(owned.unwrap()[0].value, 1);
	EXPECT_EQ(owned.unwrap()[1].value, 2);

	auto tail = items.next_chunk<2>();
	ASSERT_TRUE(tail.is_err());
	EXPECT_EQ(tail.unwrap_err().next().unwrap().value, 3);
}

TEST(IteratorPartition, SeparatesElementsInTheirOriginalOrder)
{
	auto parts { range(1, 8).partition<ArrayList>(
		[](int value) { return value % 2 == 0; }) };
	EXPECT_TRUE(
	    parts.first.iter().eq(range(1, 4).map([](int x) { return x * 2; })));
	EXPECT_TRUE(parts.second.iter().eq(
	    range(0, 4).map([](int x) { return x * 2 + 1; })));
}

TEST(IteratorPartition, HandlesEmptyAndSingleSidedResults)
{
	auto empty { range(0).partition<ArrayList>([](int) { return true; }) };
	EXPECT_EQ(empty.first.size(), 0u);
	EXPECT_EQ(empty.second.size(), 0u);

	auto all { range(2, 5).partition<ArrayList>([](int) { return true; }) };
	EXPECT_TRUE(all.first.iter().eq(range(2, 5)));
	EXPECT_EQ(all.second.size(), 0u);

	auto none { range(2, 5).partition<ArrayList>([](int) { return false; }) };
	EXPECT_EQ(none.first.size(), 0u);
	EXPECT_TRUE(none.second.iter().eq(range(2, 5)));
}
