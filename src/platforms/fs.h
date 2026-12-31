#pragma once

// Internal filesystem ABI shared by the module and the hosted backends.
using FsSize = decltype(sizeof(0));

struct FsStatus {
	int code;
	bool system_code;
};

struct FsOpenOptions {
	bool read;
	bool write;
	bool append;
	bool create;
	bool truncate;
	bool exclusive;
};

enum class FsSeek { Start, Current, End };

extern "C" {
auto commonlib_fs_open(char const *, FsOpenOptions, int *) -> FsStatus;
auto commonlib_fs_close(int) -> FsStatus;
auto commonlib_fs_read(int, char *, FsSize, FsSize *) -> FsStatus;
auto commonlib_fs_write(int, char const *, FsSize, FsSize *) -> FsStatus;
auto commonlib_fs_flush(int) -> FsStatus;
auto commonlib_fs_seek(int, long long, FsSeek, unsigned long long *)
    -> FsStatus;

// make_dir may temporarily edit the path while creating parents.
auto commonlib_fs_make_dir(char *, bool parents) -> FsStatus;
auto commonlib_fs_rename(char const *, char const *) -> FsStatus;
auto commonlib_fs_rename_no_replace(char const *, char const *, bool *)
    -> FsStatus;
// Returns a malloc-owned, slash-separated path and its root length in bytes.
auto commonlib_fs_resolve(char const *, bool canonical, char **, FsSize *)
    -> FsStatus;
auto commonlib_fs_remove(char const *, bool *) -> FsStatus;
auto commonlib_fs_exists(char const *, bool *) -> FsStatus;

auto commonlib_fs_dir_open(char const *, void **) -> FsStatus;
// A null name indicates exhaustion. A name is borrowed until next or close.
auto commonlib_fs_dir_next(void *, char const **) -> FsStatus;
auto commonlib_fs_dir_close(void *) -> void;
}

// Create missing prefixes only if the initial attempt reported a missing
// parent. The backend supplies the first component after the native root.
template<class Char, class Make, class IsSeparator>
auto fs_make_dirs(Char *path, Char *first, Make make, IsSeparator is_separator,
    int missing) -> FsStatus
{
	auto status = make(path);
	if (status.code != missing)
		return status;

	for (auto *end = first; *end; ++end) {
		if (!is_separator(*end) || end == first || is_separator(end[-1]))
			continue;
		auto separator = *end;
		*end = 0;
		status = make(path);
		*end = separator;
		if (status.code)
			return status;
	}
	return make(path);
}
