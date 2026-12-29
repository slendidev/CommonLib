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
	auto [first_ref, second_ref] = full.unwrap();
	first_ref = 15;
	EXPECT_EQ(values[0], 15);
	EXPECT_EQ(&second_ref, &values[1]);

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
	auto [first_item, second_item] = CL::move(owned).unwrap();
	EXPECT_EQ(first_item.value, 1);
	EXPECT_EQ(second_item.value, 2);

	auto tail = items.next_chunk<2>();
	ASSERT_TRUE(tail.is_err());
	EXPECT_EQ(tail.unwrap_err().next().unwrap().value, 3);
}

TEST(IteratorNextChunk, ConstArraySupportsStructuredBindings)
{
	auto const chunk = StringView("first,second").split(',').next_chunk<2>();
	ASSERT_TRUE(chunk.is_ok());
	auto const [first, second] = chunk.unwrap();
	EXPECT_EQ(first, "first");
	EXPECT_EQ(second, "second");

	auto const &[first_ref, second_ref] = chunk.unwrap();
	EXPECT_EQ(&first_ref, &chunk.unwrap()[0]);
	EXPECT_EQ(&second_ref, &chunk.unwrap()[1]);
}

TEST(IteratorArrayChunks, YieldsFullChunksLazilyAndKeepsTheTail)
{
	int visited { 0 };
	auto chunks = range(5)
	                  .map([&](int value) {
		                  ++visited;
		                  return value;
	                  })
	                  .array_chunks<2>();
	EXPECT_EQ(visited, 0);

	auto first = chunks.next();
	ASSERT_TRUE(first.is_some());
	EXPECT_EQ((*first)[0], 0);
	EXPECT_EQ((*first)[1], 1);
	EXPECT_EQ(visited, 2);

	auto second = chunks.next();
	ASSERT_TRUE(second.is_some());
	EXPECT_EQ((*second)[0], 2);
	EXPECT_EQ((*second)[1], 3);
	EXPECT_EQ(visited, 4);

	EXPECT_FALSE(chunks.next().is_some());
	EXPECT_EQ(visited, 5);
	EXPECT_FALSE(chunks.next().is_some());

	auto remainder = CL::move(chunks).into_remainder();
	ASSERT_TRUE(remainder.is_some());
	EXPECT_EQ(remainder->next().unwrap(), 4);
	EXPECT_FALSE(remainder->next().is_some());
}

TEST(IteratorArrayChunks, PreservesBorrowedReferencesInRangeLoops)
{
	int values[] { 1, 2, 3 };
	auto chunks = borrow_iter(values, values + 3).array_chunks<2>();
	for (auto [first, second] : chunks) {
		first += 10;
		second += 20;
	}
	EXPECT_EQ(values[0], 11);
	EXPECT_EQ(values[1], 22);
	EXPECT_EQ(values[2], 3);

	auto remainder = CL::move(chunks).into_remainder();
	ASSERT_TRUE(remainder.is_some());
	EXPECT_EQ(&remainder->next().unwrap(), &values[2]);
}

TEST(IteratorArrayChunks, RemainderIsAvailableOnlyAfterExhaustion)
{
	EXPECT_FALSE(range(2).array_chunks<2>().into_remainder().is_some());

	auto chunks = range(2).array_chunks<2>();
	EXPECT_TRUE(chunks.next().is_some());
	EXPECT_FALSE(chunks.next().is_some());
	auto remainder = CL::move(chunks).into_remainder();
	ASSERT_TRUE(remainder.is_some());
	EXPECT_FALSE(remainder->next().is_some());
}

TEST(SpanChunksExact, BorrowsFullChunksAndKeepsTheRemainder)
{
	int values[] { 0, 1, 2, 3, 4, 5, 6 };
	auto chunks = Span(values, 7).chunks_exact(2);
	ASSERT_EQ(chunks.remainder().size(), 1u);
	auto tail = chunks.remainder().iter();
	EXPECT_EQ(&tail.next().unwrap(), &values[6]);

	auto first = chunks.next().unwrap();
	EXPECT_EQ(first.size(), 2u);
	first[1] = 10;
	EXPECT_EQ(values[1], 10);
	EXPECT_EQ(chunks.next_back().unwrap()[0], 4);
	EXPECT_EQ(chunks.next().unwrap()[0], 2);
	EXPECT_FALSE(chunks.next().is_some());
	EXPECT_FALSE(chunks.next_back().is_some());
	EXPECT_EQ(chunks.remainder()[0], 6);
}

TEST(SpanChunksExact, HandlesExactFitsAndSpansShorterThanAChunk)
{
	int values[] { 0, 1 };
	Span const span(values, 2);
	auto exact = span.chunks_exact(2);
	static_assert(IsSameV<decltype(exact.next()), Option<Span<int const>>>);
	EXPECT_TRUE(exact.remainder().empty());
	EXPECT_TRUE(exact.next().is_some());
	EXPECT_FALSE(exact.next().is_some());

	auto short_span = span.chunks_exact(3);
	EXPECT_FALSE(short_span.next().is_some());
	EXPECT_EQ(short_span.remainder().size(), 2u);

	auto empty = Span<int>().chunks_exact(1);
	EXPECT_FALSE(empty.next().is_some());
	EXPECT_TRUE(empty.remainder().empty());
}

TEST(IteratorCollectArray, CollectsInOrderAndReturnsPartialItemsOnShortInput)
{
	auto full = range(4).collect<Array, 3>();
	ASSERT_TRUE(full.is_ok());
	auto [first, second, third] = full.unwrap();
	EXPECT_EQ(first, 0);
	EXPECT_EQ(second, 1);
	EXPECT_EQ(third, 2);

	auto partial = range(1, 3).collect<Array, 3>();
	ASSERT_TRUE(partial.is_err());
	auto &items = partial.unwrap_err();
	EXPECT_EQ(items.next().unwrap(), 1);
	EXPECT_EQ(items.next().unwrap(), 2);
	EXPECT_FALSE(items.next().is_some());

	EXPECT_TRUE((range(3).collect<Array, 0>().is_ok()));
}

TEST(IteratorCollectArray, PreservesBorrowedReferences)
{
	int values[] { 1, 2 };
	auto result = borrow_iter(values, values + 2).collect<Array, 2>();
	ASSERT_TRUE(result.is_ok());
	result.unwrap()[1] = 4;
	EXPECT_EQ(values[1], 4);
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
