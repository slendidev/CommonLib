module;

#include <errno.h>
#include <stdlib.h>

#include "platforms/fs.h"

export module CommonLib:Fs;

import :ArrayList;
import :Errors;
import :Iterator;
import :Option;
import :Path;
import :PathView;
import :Reader;
import :Result;
import :Span;
import :String;
import :StringView;
import :Types;
import :UtilityBase;
import :Writer;

namespace CL::fs::detail {

auto failure(char const *operation, FsStatus status)
    -> ErrorsV::FilesystemFailed
{
	return { operation, status.code, status.system_code };
}

auto failure(char const *operation, int code) -> ErrorsV::FilesystemFailed
{
	return { operation, code, false };
}

auto checked_path(PathView path, char const *operation) -> Result<Path, Errors>
{
	using R = Result<Path, Errors>;
	if (path.size() == 0)
		return R::Err(failure(operation, ENOENT));
	for (usize i = 0; i < path.size(); ++i) {
		if (path.data()[i] == '\0')
			return R::Err(failure(operation, EINVAL));
	}
	return Path::make(path);
}

struct ResolvedPath {
	Path path;
	usize root_length;
};

auto resolve(PathView path, bool canonical) -> Result<ResolvedPath, Errors>
{
	using R = Result<ResolvedPath, Errors>;
	auto native = checked_path(path, "Resolve path");
	if (native.is_err())
		return R::Err(native.unwrap_err());
	char *resolved;
	usize root;
	auto status
	    = commonlib_fs_resolve(native->c_str(), canonical, &resolved, &root);
	if (status.code)
		return R::Err(failure("Resolve path", status));
	auto result = Path::make(PathView(resolved));
	::free(resolved);
	if (result.is_err())
		return R::Err(result.unwrap_err());
	return R::Ok(ResolvedPath { result.unwrap(), root });
}

auto result(char const *operation, FsStatus status) -> Result<void, Errors>
{
	using R = Result<void, Errors>;
	if (status.code)
		return R::Err(failure(operation, status));
	return R::Ok();
}

auto make_directory(PathView path, bool parents) -> Result<void, Errors>
{
	auto operation = parents ? "Make directories" : "Make directory";
	auto native = checked_path(path, operation);
	if (native.is_err())
		return Result<void, Errors>::Err(native.unwrap_err());
	// The mutable buffer belongs to this invocation.
	auto buffer = move(native.unwrap()).into_string();
	return result(operation, commonlib_fs_make_dir(buffer.data(), parents));
}

}

export namespace CL::fs {

class OpenOptions;

enum class SeekFrom { Start, Current, End };

// Owns a binary, unbuffered file descriptor.
class File {
public:
	File(File const &) = delete;
	auto operator=(File const &) -> File & = delete;
	File(File &&other) noexcept
	    : m_fd(other.m_fd)
	{
		other.m_fd = -1;
	}
	auto operator=(File &&other) noexcept -> File &;
	~File();

	static auto open(PathView path) -> Result<File, Errors>;
	// Creates or truncates a file and opens it for writing.
	static auto create(PathView path) -> Result<File, Errors>;

	// A zero-byte read on a nonempty buffer indicates EOF.
	auto read(Span<char> bytes) -> Result<usize, ReadError>;
	auto write(Span<char const> bytes) -> Result<usize, WriteError>;
	auto write_all(Span<char const> bytes) -> Result<void, WriteError>;
	// Requests that the OS synchronize file contents to storage.
	auto flush() -> Result<void, WriteError>;
	auto seek(i64 offset, SeekFrom from = SeekFrom::Start)
	    -> Result<u64, Errors>;
	auto close() -> Result<void, Errors>;

private:
	friend class OpenOptions;
	explicit File(int fd)
	    : m_fd(fd)
	{
	}

	int m_fd;
};

// Starts with every flag disabled. append enables write access.
class OpenOptions {
public:
	auto read(bool value = true) -> OpenOptions &
	{
		m_read = value;
		return *this;
	}
	auto write(bool value = true) -> OpenOptions &
	{
		m_write = value;
		return *this;
	}
	auto append(bool value = true) -> OpenOptions &
	{
		m_append = value;
		return *this;
	}
	auto truncate(bool value = true) -> OpenOptions &
	{
		m_truncate = value;
		return *this;
	}
	auto create(bool value = true) -> OpenOptions &
	{
		m_create = value;
		return *this;
	}
	auto create_new(bool value = true) -> OpenOptions &
	{
		m_create_new = value;
		return *this;
	}

	// create_new atomically fails if the path already exists.
	auto open(PathView path) const -> Result<File, Errors>;

private:
	bool m_read { };
	bool m_write { };
	bool m_append { };
	bool m_truncate { };
	bool m_create { };
	bool m_create_new { };
};

// Reads bytes through EOF, including embedded NULs.
auto read_entire_file(PathView path) -> Result<ArrayList<char>, Errors>;
// Reads file bytes into a String, preserving embedded NULs.
auto read_to_string(PathView path) -> Result<String, Errors>;
auto make_dir(PathView path) -> Result<void, Errors>;
// Creates missing parents and succeeds if path is already a directory.
auto make_dirs(PathView path) -> Result<void, Errors>;
auto rename(PathView from, PathView to) -> Result<void, Errors>;
// Returns false if the destination already exists. Never replaces it.
auto rename_no_replace(PathView from, PathView to) -> Result<bool, Errors>;
// Resolves against the supplied base or the working directory. The path may
// refer to an entry that does not exist yet.
auto absolute(PathView path, PathView base = { }) -> Result<Path, Errors>;
// Rebases an existing path against the base directory, resolving symlinks.
// Returns an absolute path when the entries cannot be rebased.
auto relative_path(PathView path, PathView base) -> Result<Path, Errors>;
// Removes one entry and returns false if it was absent.
auto remove(PathView path) -> Result<bool, Errors>;
auto exists(PathView path) -> Result<bool, Errors>;

struct DirEntry {
	Path path;
	// Borrows from this entry.
	auto file_name() const & -> StringView
	{
		return path.file_name().unwrap_or(StringView { });
	}
	auto file_name() const && -> StringView = delete;
};

class ReadDir : public Iterator<ReadDir> {
public:
	ReadDir(ReadDir const &) = delete;
	auto operator=(ReadDir const &) -> ReadDir & = delete;
	ReadDir(ReadDir &&other) noexcept;
	auto operator=(ReadDir &&other) noexcept -> ReadDir &;
	~ReadDir();

	// An iteration error is yielded once, followed by exhaustion.
	auto next() -> Option<Result<DirEntry, Errors>>;

private:
	friend auto read_dir(PathView path) -> Result<ReadDir, Errors>;
	explicit ReadDir(Path root, void *entries)
	    : m_root(move(root))
	    , m_entries(entries)
	{
	}

	auto close() -> void;

	Path m_root;
	void *m_entries;
};

// Iterates immediate children in native order, omitting "." and "..".
auto read_dir(PathView path) -> Result<ReadDir, Errors>;

}

namespace CL::fs {

auto OpenOptions::open(PathView path) const -> Result<File, Errors>
{
	using R = Result<File, Errors>;
	bool writable = m_write || m_append;
	if ((!m_read && !writable)
	    || ((m_truncate || m_create || m_create_new) && !writable)
	    || (m_append && m_truncate && !m_create_new))
		return R::Err(detail::failure("Open file", EINVAL));

	auto native = detail::checked_path(path, "Open file");
	if (native.is_err())
		return R::Err(native.unwrap_err());

	FsOpenOptions options { m_read, writable, m_append, m_create, m_truncate,
		m_create_new };
	int fd;
	auto status = commonlib_fs_open(native->c_str(), options, &fd);
	if (status.code)
		return R::Err(detail::failure("Open file", status));
	return R::Ok(File(fd));
}

auto File::open(PathView path) -> Result<File, Errors>
{
	return OpenOptions().read().open(path);
}

auto File::create(PathView path) -> Result<File, Errors>
{
	return OpenOptions().write().create().truncate().open(path);
}

File::~File()
{
	if (m_fd >= 0)
		commonlib_fs_close(m_fd);
}

auto File::operator=(File &&other) noexcept -> File &
{
	if (this != &other) {
		File previous(m_fd);
		m_fd = other.m_fd;
		other.m_fd = -1;
	}
	return *this;
}

auto File::close() -> Result<void, Errors>
{
	using R = Result<void, Errors>;
	int fd = m_fd;
	m_fd = -1;
	if (fd < 0)
		return R::Ok();
	return detail::result("Close file", commonlib_fs_close(fd));
}

auto File::read(Span<char> bytes) -> Result<usize, ReadError>
{
	using R = Result<usize, ReadError>;
	if (m_fd < 0)
		return R::Err(detail::failure("Read file", EBADF));
	if (bytes.size() == 0)
		return R::Ok(0);
	usize count;
	auto status = commonlib_fs_read(m_fd, bytes.data(), bytes.size(), &count);
	if (status.code)
		return R::Err(detail::failure("Read file", status));
	return R::Ok(count);
}

auto File::write(Span<char const> bytes) -> Result<usize, WriteError>
{
	using R = Result<usize, WriteError>;
	if (m_fd < 0)
		return R::Err(detail::failure("Write file", EBADF));
	if (bytes.size() == 0)
		return R::Ok(0);
	usize count;
	auto status = commonlib_fs_write(m_fd, bytes.data(), bytes.size(), &count);
	if (status.code)
		return R::Err(detail::failure("Write file", status));
	return R::Ok(count);
}

auto File::write_all(Span<char const> bytes) -> Result<void, WriteError>
{
	return WriterRef(*this).write_all(bytes);
}

auto File::flush() -> Result<void, WriteError>
{
	if (m_fd < 0)
		return Result<void, WriteError>::Err(
		    detail::failure("Flush file", EBADF));
	return detail::result("Flush file", commonlib_fs_flush(m_fd));
}

auto File::seek(i64 offset, SeekFrom from) -> Result<u64, Errors>
{
	using R = Result<u64, Errors>;
	if (m_fd < 0)
		return R::Err(detail::failure("Seek file", EBADF));

	FsSeek origin;
	switch (from) {
	case SeekFrom::Start:
		origin = FsSeek::Start;
		break;
	case SeekFrom::Current:
		origin = FsSeek::Current;
		break;
	case SeekFrom::End:
		origin = FsSeek::End;
		break;
	default:
		return R::Err(detail::failure("Seek file", EINVAL));
	}
	unsigned long long position;
	auto status = commonlib_fs_seek(m_fd, offset, origin, &position);
	if (status.code)
		return R::Err(detail::failure("Seek file", status));
	if (position > static_cast<u64>(-1))
		return R::Err(detail::failure("Seek file", ERANGE));
	return R::Ok(static_cast<u64>(position));
}

auto read_entire_file(PathView path) -> Result<ArrayList<char>, Errors>
{
	using R = Result<ArrayList<char>, Errors>;
	auto file = File::open(path);
	if (file.is_err())
		return R::Err(file.unwrap_err());

	ArrayList<char> contents;
	char buffer[8192];
	for (;;) {
		auto count = file->read(Span<char> { buffer, sizeof(buffer) });
		if (count.is_err())
			return R::Err(count.unwrap_err());
		if (*count == 0)
			return R::Ok(move(contents));

		if (*count > static_cast<usize>(-1) - contents.size())
			return R::Err(ErrorsV::OutOfMemory { });
		auto reserved = contents.reserve(contents.size() + *count);
		if (reserved.is_err())
			return R::Err(reserved.unwrap_err());
		for (usize i = 0; i < *count; ++i)
			contents.push(buffer[i]);
	}
}

auto read_to_string(PathView path) -> Result<String, Errors>
{
	auto contents = read_entire_file(path);
	if (contents.is_err())
		return Result<String, Errors>::Err(contents.unwrap_err());
	return String::make(StringView(contents->data(), contents->size()));
}

auto make_dir(PathView path) -> Result<void, Errors>
{
	return detail::make_directory(path, false);
}

auto make_dirs(PathView path) -> Result<void, Errors>
{
	return detail::make_directory(path, true);
}

auto rename(PathView from, PathView to) -> Result<void, Errors>
{
	using R = Result<void, Errors>;
	auto source = detail::checked_path(from, "Rename");
	if (source.is_err())
		return R::Err(source.unwrap_err());
	auto destination = detail::checked_path(to, "Rename");
	if (destination.is_err())
		return R::Err(destination.unwrap_err());
	return detail::result(
	    "Rename", commonlib_fs_rename(source->c_str(), destination->c_str()));
}

auto rename_no_replace(PathView from, PathView to) -> Result<bool, Errors>
{
	using R = Result<bool, Errors>;
	auto source = detail::checked_path(from, "Rename");
	if (source.is_err())
		return R::Err(source.unwrap_err());
	auto destination = detail::checked_path(to, "Rename");
	if (destination.is_err())
		return R::Err(destination.unwrap_err());
	bool renamed;
	auto status = commonlib_fs_rename_no_replace(
	    source->c_str(), destination->c_str(), &renamed);
	if (status.code)
		return R::Err(detail::failure("Rename", status));
	return R::Ok(renamed);
}

auto absolute(PathView path, PathView base) -> Result<Path, Errors>
{
	using R = Result<Path, Errors>;
	bool rooted = path.has_root();
#if defined(_WIN32)
	auto text = path.as_string();
	rooted |= (!text.is_empty() && text.data()[0] == '\\')
	    || (text.size() >= 2 && text.data()[1] == ':');
#endif
	if (path.is_empty())
		return R::Err(detail::failure("Resolve path", ENOENT));
	Path joined;
	if (!rooted && !base.is_empty()) {
		joined = base.join(path);
		path = joined.view();
	}
	auto resolved = detail::resolve(path, false);
	if (resolved.is_err())
		return R::Err(resolved.unwrap_err());
	return R::Ok(move(resolved->path));
}

auto relative_path(PathView path, PathView base) -> Result<Path, Errors>
{
	using R = Result<Path, Errors>;
	auto target = detail::resolve(path, true);
	auto directory
	    = detail::resolve(base.is_empty() ? PathView(".") : base, true);
	if (target.is_err() || directory.is_err())
		return absolute(path);

	auto target_text = target->path.as_string();
	auto base_text = directory->path.as_string();
	if (target_text.substring(0, target->root_length)
	    != base_text.substring(0, directory->root_length))
		return R::Ok(move(target->path));

	PathComponents target_parts(target_text.substring(target->root_length));
	PathComponents base_parts(base_text.substring(directory->root_length));
	Path relative;
	auto target_part = target_parts.next();
	auto base_part = base_parts.next();
	while (target_part && base_part && *target_part == *base_part) {
		target_part = target_parts.next();
		base_part = base_parts.next();
	}
	for (; base_part; base_part = base_parts.next())
		relative.push(PathView(".."));
	for (; target_part; target_part = target_parts.next())
		relative.push(PathView(target_part->text));
	if (relative.is_empty())
		relative = Path(".");
	return R::Ok(move(relative));
}

auto remove(PathView path) -> Result<bool, Errors>
{
	using R = Result<bool, Errors>;
	auto native = detail::checked_path(path, "Remove");
	if (native.is_err())
		return R::Err(native.unwrap_err());
	bool removed;
	auto status = commonlib_fs_remove(native->c_str(), &removed);
	if (status.code)
		return R::Err(detail::failure("Remove", status));
	return R::Ok(removed);
}

auto exists(PathView path) -> Result<bool, Errors>
{
	using R = Result<bool, Errors>;
	auto native = detail::checked_path(path, "Check path");
	if (native.is_err())
		return R::Err(native.unwrap_err());
	bool present;
	auto status = commonlib_fs_exists(native->c_str(), &present);
	if (status.code)
		return R::Err(detail::failure("Check path", status));
	return R::Ok(present);
}

auto read_dir(PathView path) -> Result<ReadDir, Errors>
{
	using R = Result<ReadDir, Errors>;
	auto native = detail::checked_path(path, "Open directory");
	if (native.is_err())
		return R::Err(native.unwrap_err());
	void *entries;
	auto status = commonlib_fs_dir_open(native->c_str(), &entries);
	if (status.code)
		return R::Err(detail::failure("Open directory", status));
	return R::Ok(ReadDir(move(native.unwrap()), entries));
}

ReadDir::ReadDir(ReadDir &&other) noexcept
    : m_root(move(other.m_root))
    , m_entries(other.m_entries)
{
	other.m_entries = nullptr;
}

auto ReadDir::operator=(ReadDir &&other) noexcept -> ReadDir &
{
	if (this != &other) {
		close();
		m_root = move(other.m_root);
		m_entries = other.m_entries;
		other.m_entries = nullptr;
	}
	return *this;
}

ReadDir::~ReadDir() { close(); }

auto ReadDir::close() -> void
{
	if (m_entries)
		commonlib_fs_dir_close(m_entries);
	m_entries = nullptr;
}

auto ReadDir::next() -> Option<Result<DirEntry, Errors>>
{
	using R = Result<DirEntry, Errors>;
	if (!m_entries)
		return { };

	char const *name;
	auto status = commonlib_fs_dir_next(m_entries, &name);
	if (status.code) {
		close();
		return R::Err(detail::failure("Read directory", status));
	}
	if (!name) {
		close();
		return { };
	}

	StringView component(name);
	auto root = m_root.as_string();
	auto separator = m_root.has_trailing_sep() ? 0u : 1u;
	auto path
	    = ArrayList<char>::make(root.size() + separator + component.size());
	if (path.is_ok()) {
		for (usize i = 0; i < root.size(); ++i)
			path->push(root.data()[i]);
		if (separator)
			path->push('/');
		for (usize i = 0; i < component.size(); ++i)
			path->push(component.data()[i]);
		auto entry = Path::make(StringView(path->data(), path->size()));
		if (entry.is_ok())
			return R::Ok(DirEntry { move(entry.unwrap()) });
		close();
		return R::Err(entry.unwrap_err());
	}
	close();
	return R::Err(path.unwrap_err());
}

}
