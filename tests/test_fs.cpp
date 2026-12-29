#include <gtest/gtest.h>
#include <time.h>

import CommonLib;

using namespace CL;

static_assert(Reader<fs::File>);
static_assert(Writer<fs::File>);

namespace {

constexpr auto renamed_name = "renamed-\xc3\xa9";

class FilesystemTest : public testing::Test {
protected:
	void SetUp() override
	{
		timespec now { };
		ASSERT_EQ(timespec_get(&now, TIME_UTC), TIME_UTC);
		auto candidate = Path(format(
		    "commonlib-fs-{}-{}", static_cast<i64>(now.tv_sec), now.tv_nsec));
		ASSERT_TRUE(fs::make_dir(candidate).is_ok());
		root = move(candidate);
	}

	void TearDown() override
	{
		if (root.is_empty())
			return;
		// Remove only the paths this fixture can create.
		for (auto suffix : { "data", "parent/child/original",
		         "parent/child/renamed-\xc3\xa9", "parent/child", "parent" }) {
			auto entry = root / suffix;
			EXPECT_TRUE(fs::remove(entry).is_ok());
		}
		EXPECT_TRUE(fs::remove(root).is_ok());
	}

	Path root;
};

}

TEST_F(FilesystemTest, BinaryReadWriteSeekAndOpenModes)
{
	auto path = root / "data";
	ASSERT_TRUE(fs::File::open(path).is_err());
	ASSERT_TRUE(fs::OpenOptions().read().truncate().open(path).is_err());

	auto file = fs::OpenOptions().read().write().create_new().open(path);
	ASSERT_TRUE(file.is_ok());
	char const bytes[] = { 'a', '\0', '\n' };
	ASSERT_TRUE(
	    file->write_all(Span<char const>(bytes, sizeof(bytes))).is_ok());
	ASSERT_TRUE(file->flush().is_ok());
	ASSERT_TRUE(file->seek(-2, fs::SeekFrom::End).is_ok());
	char tail[4] { };
	auto read = file->read(Span<char>(tail, sizeof(tail)));
	ASSERT_TRUE(read.is_ok());
	EXPECT_EQ(*read, 2u);
	EXPECT_EQ(tail[0], '\0');
	EXPECT_EQ(tail[1], '\n');
	read = file->read(Span<char>(tail, sizeof(tail)));
	ASSERT_TRUE(read.is_ok());
	EXPECT_EQ(*read, 0u);
	ASSERT_TRUE(file->close().is_ok());
	EXPECT_TRUE(file->read(Span<char>(tail, sizeof(tail))).is_err());
	EXPECT_TRUE(fs::OpenOptions().write().create_new().open(path).is_err());

	auto append = fs::OpenOptions().append().open(path);
	ASSERT_TRUE(append.is_ok());
	ASSERT_TRUE(append->seek(0).is_ok());
	ASSERT_TRUE(append->write_all(Span<char const>("z", 1)).is_ok());
	ASSERT_TRUE(append->close().is_ok());
	auto contents = fs::read_entire_file(path);
	ASSERT_TRUE(contents.is_ok());
	ASSERT_EQ(contents->size(), 4u);
	EXPECT_EQ((*contents)[0], 'a');
	EXPECT_EQ((*contents)[1], '\0');
	EXPECT_EQ((*contents)[2], '\n');
	EXPECT_EQ((*contents)[3], 'z');
	auto string = fs::read_to_string(path);
	ASSERT_TRUE(string.is_ok());
	EXPECT_EQ(string->view(), StringView("a\0\nz", 4));
	auto missing = root / "missing";
	EXPECT_TRUE(fs::read_to_string(missing).is_err());

	auto truncated = fs::File::create(path);
	ASSERT_TRUE(truncated.is_ok());
	ASSERT_TRUE(truncated->close().is_ok());
	contents = fs::read_entire_file(path);
	ASSERT_TRUE(contents.is_ok());
	EXPECT_EQ(contents->size(), 0u);
	string = fs::read_to_string(path);
	ASSERT_TRUE(string.is_ok());
	EXPECT_EQ(string->size(), 0u);
}

TEST_F(FilesystemTest, DirectoriesRenameAndIteration)
{
	auto parent = root / "parent";
	auto child = parent / "child";
	EXPECT_TRUE(fs::make_dirs(child).is_ok());
	EXPECT_TRUE(fs::make_dirs(child).is_ok());
	EXPECT_TRUE(fs::make_dir(child).is_err());

	auto original = child / "original";
	auto renamed = child / renamed_name;
	auto file = fs::File::create(original);
	ASSERT_TRUE(file.is_ok());
	ASSERT_TRUE(file->close().is_ok());
	ASSERT_TRUE(fs::rename(original, renamed).is_ok());
	auto old_exists = fs::exists(original);
	ASSERT_TRUE(old_exists.is_ok());
	EXPECT_FALSE(*old_exists);
	EXPECT_TRUE(fs::make_dirs(renamed).is_err());
	EXPECT_TRUE(fs::read_dir(renamed).is_err());

	auto entries = fs::read_dir(child);
	ASSERT_TRUE(entries.is_ok());
	auto iterator = move(entries.unwrap());
	EXPECT_TRUE(entries->next().is_none());
	usize count = 0;
	for (auto const &entry : iterator) {
		ASSERT_TRUE(entry.is_ok());
		EXPECT_EQ(entry->file_name(), renamed_name);
		EXPECT_TRUE(entry->path == renamed);
		++count;
	}
	EXPECT_EQ(count, 1u);
	EXPECT_TRUE(iterator.next().is_none());

	auto removed = fs::remove(renamed);
	ASSERT_TRUE(removed.is_ok());
	EXPECT_TRUE(*removed);
	removed = fs::remove(renamed);
	ASSERT_TRUE(removed.is_ok());
	EXPECT_FALSE(*removed);
	auto empty = fs::read_dir(child);
	ASSERT_TRUE(empty.is_ok());
	EXPECT_TRUE(empty->next().is_none());
	char const malformed[] = { 'x', '\0', 'y' };
	EXPECT_TRUE(
	    fs::File::open(PathView(StringView(malformed, sizeof(malformed))))
	        .is_err());
}
