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
