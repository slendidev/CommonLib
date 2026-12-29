#include <gtest/gtest.h>

import CommonLib;

using namespace CL;

template<typename T>
concept BorrowsPathParts = requires(T &&path) {
	static_cast<T &&>(path).parent();
	static_cast<T &&>(path).extension();
	static_cast<T &&>(path).components();
};

static_assert(BorrowsPathParts<Path &>);
static_assert(BorrowsPathParts<PathView>);
static_assert(!BorrowsPathParts<Path>);

static_assert(PathView("/archive//./file.tar.gz/").file_name().unwrap_or("")
    == "file.tar.gz");
static_assert(PathView("file.tar.gz").file_stem().unwrap_or("") == "file.tar");
static_assert(PathView("file.tar.gz").file_prefix().unwrap_or("") == "file");
static_assert(PathView("file.tar.gz").file_extension().unwrap_or("") == "gz");
static_assert(PathView(".profile").file_extension().is_none());
static_assert(PathView("file.").file_extension().is_some());
static_assert(PathView("dir/..").file_name().is_none());
static_assert(PathView("/").parent().is_none());
static_assert(PathView("file").parent().is_some());
static_assert(PathView("a//./b/") == "a/b");
static_assert(PathView("./a") != "a");
static_assert(PathView("a/../b") != "b");
static_assert(PathView("a\\b").file_name().unwrap_or("") == "a\\b");

TEST(Paths, ComponentsAndAncestors)
{
	auto parts = PathView("/a//./b/../").components();
	EXPECT_EQ(parts.next()->kind, PathComponentKind::Root);
	EXPECT_EQ(parts.next_back()->kind, PathComponentKind::ParentDirectory);
	EXPECT_EQ(parts.remaining(), "a//./b");
	EXPECT_EQ(parts.next_back()->text, "b");
	EXPECT_EQ(parts.next()->text, "a");
	EXPECT_TRUE(parts.next().is_none());
	EXPECT_TRUE(parts.next_back().is_none());

	auto ancestors = PathView("a/b/").ancestors();
	EXPECT_EQ(ancestors.next()->as_string(), "a/b/");
	EXPECT_EQ(ancestors.next()->as_string(), "a");
	EXPECT_TRUE(ancestors.next()->is_empty());
	EXPECT_TRUE(ancestors.next().is_none());
}

TEST(Paths, PrefixSuffixAndNormalization)
{
	PathView full("/a//./b/c");
	auto const suffix = full.strip_prefix("/a/b/");
	ASSERT_TRUE(suffix.is_some());
	EXPECT_EQ(suffix->as_string(), "c");
	EXPECT_TRUE(full.ends_with("b/./c/"));
	EXPECT_FALSE(full.starts_with("/ab"));
	EXPECT_FALSE(full.ends_with("bc"));
	EXPECT_EQ(CL::to_hash(full), CL::to_hash(Path("/a/b/c/")));

	auto const normalized = PathView("/a/./b/../c").normalize_lexically();
	ASSERT_TRUE(normalized.is_some());
	EXPECT_EQ(normalized->as_string(), "/a/c");
	EXPECT_TRUE(PathView("a/../../c").normalize_lexically().is_none());
}

TEST(Paths, OwnershipAndMutation)
{
	Path path("/tmp/archive.tar.gz/");
	auto const alias = path.file_extension();
	ASSERT_TRUE(alias.is_some());
	EXPECT_TRUE(path.set_extension(*alias));
	EXPECT_EQ(path.as_string(), "/tmp/archive.tar.gz");
	EXPECT_TRUE(path.add_extension("bak"));
	EXPECT_EQ(path.as_string(), "/tmp/archive.tar.gz.bak");
	EXPECT_FALSE(path.set_extension("bad/name"));
	EXPECT_TRUE(path.set_extension(""));
	EXPECT_EQ(path.as_string(), "/tmp/archive.tar.gz");

	path.set_file_name("new.txt");
	EXPECT_EQ(path.as_string(), "/tmp/new.txt");
	path.push(path.filename());
	EXPECT_EQ(path.as_string(), "/tmp/new.txt/new.txt");
	EXPECT_TRUE(path.pop());
	EXPECT_EQ(path.as_string(), "/tmp/new.txt");
	auto const replacement = path.view().join("/replacement");
	EXPECT_EQ(replacement.as_string(), "/replacement");
	path.set_trailing_sep(true);
	EXPECT_EQ(path.as_string(), "/tmp/new.txt/");
	EXPECT_TRUE(path.pop_trailing_sep());
	EXPECT_EQ(path.as_string(), "/tmp/new.txt");
}

TEST(Paths, DisplayAndDebugPreserveSpelling)
{
	Path path("photos//./café\".png");
	PathView view = path;
	EXPECT_EQ(format("{}", path), "photos//./café\".png");
	EXPECT_EQ(format("{}", view), "photos//./café\".png");
	EXPECT_EQ(format("{:?}", path), "\"photos//./café\\\".png\"");
	EXPECT_EQ(format("{:?}", view), "\"photos//./café\\\".png\"");
	EXPECT_EQ(format("{:.1}", PathView("é")), "");
}
