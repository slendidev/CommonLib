#include <gtest/gtest.h>

#include <utility>
#include <vector>

import CommonLib;

using namespace CL;

TEST(TreeMap, InsertLookupAndReplacement)
{
	TreeMap<int, int> map;
	EXPECT_TRUE(map.is_empty());
	EXPECT_FALSE(map.get(7));
	EXPECT_FALSE(map.contains(7));

	ASSERT_TRUE(map.insert(7, 42).is_ok());
	ASSERT_TRUE(map.insert(3, 18).is_ok());
	EXPECT_TRUE(map.insert(7, 99).is_err());
	EXPECT_EQ(map.size(), 2u);
	ASSERT_TRUE(map.get(7));
	EXPECT_EQ(map.get(7).unwrap(), 42);

	map.insert_or_replace(7, 65);
	map.insert_or_replace(11, 83);
	EXPECT_EQ(map.size(), 3u);
	EXPECT_EQ(map.get(7).unwrap(), 65);
	EXPECT_EQ(map.get(11).unwrap(), 83);
	map.get(3).unwrap() = 24;
	TreeMap<int, int> const &view = map;
	EXPECT_EQ(view.get(3).unwrap(), 24);
	EXPECT_TRUE(view.contains(11));
	EXPECT_FALSE(view.get(12));
}

TEST(TreeMap, IterationIsOrderedAndCanAlternateEnds)
{
	TreeMap<int, int> map { { 8, 80 }, { 2, 20 }, { 6, 60 }, { 4, 40 },
		{ 10, 100 } };
	auto it = map.iter();
	EXPECT_EQ(it.next().unwrap().key, 2);
	EXPECT_EQ(it.next_back().unwrap().key, 10);
	EXPECT_EQ(it.next_back().unwrap().key, 8);
	EXPECT_EQ(it.next().unwrap().key, 4);
	EXPECT_EQ(it.next_back().unwrap().key, 6);
	EXPECT_FALSE(it.next());
	EXPECT_FALSE(it.next_back());

	TreeMap<int, int> const &view = map;
	std::vector<int> keys;
	auto const_it = view.iter();
	while (auto entry = const_it.next())
		keys.push_back(entry->key);
	EXPECT_EQ(keys, (std::vector<int> { 2, 4, 6, 8, 10 }));
}

TEST(TreeMap, RemovePreservesRemainingEntriesAndOrder)
{
	TreeMap<int, int> map { { 8, 80 }, { 4, 40 }, { 12, 120 }, { 2, 20 },
		{ 6, 60 }, { 10, 100 }, { 14, 140 }, { 9, 90 }, { 11, 110 } };
	EXPECT_FALSE(map.remove(99));
	EXPECT_EQ(map.size(), 9u);
	auto removed = map.remove(8);
	ASSERT_TRUE(removed);
	EXPECT_EQ(removed.unwrap(), 80);
	EXPECT_FALSE(map.contains(8));
	ASSERT_TRUE(map.remove(2));
	ASSERT_TRUE(map.remove(12));
	auto ten = map.remove(10);
	ASSERT_TRUE(ten);
	EXPECT_EQ(ten.unwrap(), 100);
	EXPECT_FALSE(map.remove(10));
	EXPECT_EQ(map.size(), 5u);

	std::vector<int> keys;
	auto it = map.iter();
	while (auto entry = it.next()) {
		keys.push_back(entry->key);
		EXPECT_EQ(entry->value, entry->key * 10);
	}
	EXPECT_EQ(keys, (std::vector<int> { 4, 6, 9, 11, 14 }));
	map.clear();
	EXPECT_TRUE(map.is_empty());
	EXPECT_EQ(map.size(), 0u);
	EXPECT_FALSE(map.iter().next());
	ASSERT_TRUE(map.insert(5, 55).is_ok());
	EXPECT_EQ(map.get(5).unwrap(), 55);
}

TEST(TreeMap, CopiesAreIndependentAndMovesTransferContents)
{
	TreeMap<int, int> original { { 5, 50 }, { 1, 10 }, { 9, 90 } };
	TreeMap<int, int> copy { original };
	copy.insert_or_replace(5, 55);
	EXPECT_EQ(original.get(5).unwrap(), 50);
	EXPECT_EQ(copy.get(5).unwrap(), 55);

	TreeMap<int, int> assigned { { 20, 200 } };
	assigned = original;
	EXPECT_FALSE(assigned.contains(20));
	EXPECT_EQ(assigned.get(9).unwrap(), 90);
	assigned.remove(1);
	EXPECT_TRUE(original.contains(1));

	TreeMap<int, int> moved { std::move(copy) };
	EXPECT_EQ(moved.size(), 3u);
	EXPECT_EQ(moved.get(5).unwrap(), 55);
	EXPECT_TRUE(copy.is_empty());
	assigned = std::move(moved);
	EXPECT_EQ(assigned.size(), 3u);
	EXPECT_EQ(assigned.get(1).unwrap(), 10);
	EXPECT_TRUE(moved.is_empty());
}
