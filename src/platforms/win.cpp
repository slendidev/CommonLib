#define WIN32_LEAN_AND_MEAN
#if COMMONLIB_ENABLE_HOSTED && !defined(_WIN32_WINNT)
#	define _WIN32_WINNT 0x0602
#endif
#if COMMONLIB_ENABLE_HOSTED
#	include <cstddef>
#	include <errno.h>
#	include <fcntl.h>
#	include <io.h>
#	include <limits.h>
#	include <stdio.h>
#	include <stdlib.h>
#	include <sys/stat.h>

#	include "fs.h"
#endif
#include <cstring>
#include <windows.h>

extern "C" bool commonlib_platform_monotonic_now(
    unsigned long long *value) noexcept
{
#if COMMONLIB_ENABLE_HOSTED
	LARGE_INTEGER counter, frequency;
	if (!QueryPerformanceCounter(&counter)
	    || !QueryPerformanceFrequency(&frequency) || frequency.QuadPart <= 0)
		return false;
	auto ticks = static_cast<unsigned long long>(counter.QuadPart);
	auto hz = static_cast<unsigned long long>(frequency.QuadPart);
	*value = (ticks / hz) * 1000000000ULL
	    + static_cast<unsigned long long>(
	        static_cast<double>(ticks % hz) * 1e9 / hz);
	return true;
#else
	(void)value;
	return false;
#endif
}

extern "C" bool commonlib_platform_unix_seconds(long long *value) noexcept
{
#if COMMONLIB_ENABLE_HOSTED
	FILETIME now;
	GetSystemTimeAsFileTime(&now);
	auto ticks = (static_cast<unsigned long long>(now.dwHighDateTime) << 32)
	    | now.dwLowDateTime;
	*value = static_cast<long long>(ticks / 10000000ULL) - 11644473600LL;
	return true;
#else
	(void)value;
	return false;
#endif
}

extern "C" [[noreturn]] auto commonlib_platform_panic(
    char const *message) noexcept -> void
{
	if (message != nullptr) {
		::OutputDebugStringA(message);
		::OutputDebugStringA("\r\n");

		DWORD written { 0 };
		HANDLE err { ::GetStdHandle(STD_ERROR_HANDLE) };
		if (err != INVALID_HANDLE_VALUE && err != nullptr) {
			::WriteFile(err, message, static_cast<DWORD>(std::strlen(message)),
			    &written, nullptr);
			::WriteFile(err, "\r\n", 2, &written, nullptr);
		}
	}

	::ExitProcess(1);
}

#if COMMONLIB_ENABLE_HOSTED
extern "C" auto commonlib_platform_read_stdin(
    char *data, std::size_t size, std::size_t *count) -> bool
{
	auto input { ::GetStdHandle(STD_INPUT_HANDLE) };
	auto length { static_cast<DWORD>(size > MAXDWORD ? MAXDWORD : size) };
	DWORD read { 0 };
	if (!::ReadFile(input, data, length, &read, nullptr)) {
		auto error { ::GetLastError() };
		if (error != ERROR_BROKEN_PIPE && error != ERROR_HANDLE_EOF)
			return false;
	}

	*count = read;
	return true;
}

extern "C" auto commonlib_platform_write_standard(
    bool error, char const *data, std::size_t size, std::size_t *count) -> bool
{
	auto output { ::GetStdHandle(
		error ? STD_ERROR_HANDLE : STD_OUTPUT_HANDLE) };
	auto length { static_cast<DWORD>(size > MAXDWORD ? MAXDWORD : size) };
	DWORD written { 0 };
	if (!::WriteFile(output, data, length, &written, nullptr))
		return false;

	*count = written;
	return true;
}

extern "C" auto commonlib_platform_futex_wait(
    unsigned int *address, unsigned int expected) noexcept -> void
{
	static_assert(sizeof(unsigned int) == 4);
	if (!::WaitOnAddress(address, &expected, sizeof(expected), INFINITE))
		commonlib_platform_panic("Native futex wait failed");
}

extern "C" auto commonlib_platform_futex_wake(
    unsigned int *address, bool all) noexcept -> void
{
	if (all)
		::WakeByAddressAll(address);
	else
		::WakeByAddressSingle(address);
}

namespace {

struct ThreadStart {
	void *(*entry)(void *) noexcept;
	void *context;
};

auto WINAPI run_thread(void *argument) noexcept -> DWORD
{
	auto *start { static_cast<ThreadStart *>(argument) };
	auto entry { start->entry };
	auto *context { start->context };
	::HeapFree(::GetProcessHeap(), 0, start);
	entry(context);
	return 0;
}

}

extern "C" auto commonlib_platform_thread_start(
    void *(*entry)(void *) noexcept, void *context) noexcept -> void *
{
	auto heap { ::GetProcessHeap() };
	auto *start { static_cast<ThreadStart *>(
		::HeapAlloc(heap, 0, sizeof(ThreadStart))) };
	if (start == nullptr)
		return nullptr;
	ThreadStart arguments { entry, context };
	std::memcpy(start, &arguments, sizeof(arguments));

	auto thread { ::CreateThread(nullptr, 0, run_thread, start, 0, nullptr) };
	if (thread == nullptr)
		::HeapFree(heap, 0, start);
	return thread;
}

extern "C" auto commonlib_platform_thread_join(void *handle) noexcept -> bool
{
	if (::GetThreadId(handle) == ::GetCurrentThreadId()
	    || ::WaitForSingleObject(handle, INFINITE) != WAIT_OBJECT_0)
		return false;
	return ::CloseHandle(handle) != FALSE;
}

extern "C" auto commonlib_platform_thread_detach(void *handle) noexcept -> bool
{
	return ::CloseHandle(handle) != FALSE;
}
#endif

#if COMMONLIB_ENABLE_HOSTED
namespace {

auto fs_windows_error(DWORD code = ::GetLastError()) -> FsStatus
{
	return { static_cast<int>(code), true };
}

auto fs_missing(DWORD code) -> bool
{
	return code == ERROR_FILE_NOT_FOUND || code == ERROR_PATH_NOT_FOUND
	    || code == ERROR_DIRECTORY;
}

class WidePath {
public:
	explicit WidePath(char const *path, int spare = 0)
	{
		int size = ::MultiByteToWideChar(
		    CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, nullptr, 0);
		if (!size) {
			status = fs_windows_error();
			return;
		}
		if (size > INT_MAX - spare) {
			status = { ENOMEM, false };
			return;
		}
		text = static_cast<wchar_t *>(
		    malloc((static_cast<FsSize>(size) + static_cast<FsSize>(spare))
		        * sizeof(wchar_t)));
		if (!text) {
			status = { ENOMEM, false };
			return;
		}
		if (!::MultiByteToWideChar(
		        CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, text, size)) {
			status = fs_windows_error();
			return;
		}
		for (auto *ch = text; *ch; ++ch) {
			if (*ch == L'/')
				*ch = L'\\';
		}
		length = size - 1;
	}

	WidePath(WidePath const &) = delete;
	auto operator=(WidePath const &) -> WidePath & = delete;
	~WidePath() { free(text); }

	wchar_t *text { };
	int length { };
	FsStatus status { };
};

auto fs_after_root(wchar_t *path) -> wchar_t *
{
	auto separator = [](wchar_t ch) { return ch == L'\\'; };
	auto *first = path;
	if (first[0] == L'\\' && first[1] == L'\\') {
		first += 2;
		if ((first[0] == L'?' || first[0] == L'.') && separator(first[1])) {
			first += 2;
			if ((first[0] == L'U' || first[0] == L'u')
			    && (first[1] == L'N' || first[1] == L'n')
			    && (first[2] == L'C' || first[2] == L'c')
			    && separator(first[3])) {
				first += 4;
			} else {
				while (*first && !separator(*first))
					++first;
				while (separator(*first))
					++first;
				return first;
			}
		}
		// Skip the UNC server and share.
		for (int component = 0; component < 2; ++component) {
			while (separator(*first))
				++first;
			while (*first && !separator(*first))
				++first;
		}
	} else if (first[0] && first[1] == L':') {
		first += 2;
	}
	while (separator(*first))
		++first;
	return first;
}

auto fs_attributes(wchar_t const *path, DWORD &attributes) -> FsStatus
{
	attributes = ::GetFileAttributesW(path);
	if (attributes == INVALID_FILE_ATTRIBUTES)
		return fs_windows_error();
	if (!(attributes & FILE_ATTRIBUTE_REPARSE_POINT))
		return { };

	auto target = ::CreateFileW(path, 0,
	    FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
	    OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
	if (target == INVALID_HANDLE_VALUE)
		return fs_windows_error();
	BY_HANDLE_FILE_INFORMATION info;
	auto status = ::GetFileInformationByHandle(target, &info)
	    ? FsStatus { }
	    : fs_windows_error();
	::CloseHandle(target);
	if (!status.code)
		attributes = info.dwFileAttributes;
	return status;
}

struct FsDirectory {
	HANDLE search;
	WIN32_FIND_DATAW entry;
	bool first;
	char name[MAX_PATH * 4];
};

}

extern "C" auto commonlib_fs_open(
    char const *path, FsOpenOptions options, int *out) -> FsStatus
{
	WidePath native(path);
	if (native.status.code)
		return native.status;
	int flags
	    = options.read ? (options.write ? _O_RDWR : _O_RDONLY) : _O_WRONLY;
	flags |= _O_BINARY | _O_NOINHERIT;
	if (options.append)
		flags |= _O_APPEND;
	if (options.exclusive)
		flags |= _O_CREAT | _O_EXCL;
	else {
		if (options.create)
			flags |= _O_CREAT;
		if (options.truncate)
			flags |= _O_TRUNC;
	}
	int fd = ::_wopen(native.text, flags, _S_IREAD | _S_IWRITE);
	if (fd < 0)
		return { errno, false };
	*out = fd;
	return { };
}

extern "C" auto commonlib_fs_close(int fd) -> FsStatus
{
	if (::_close(fd) < 0)
		return { errno, false };
	return { };
}

extern "C" auto commonlib_fs_read(int fd, char *bytes, FsSize size, FsSize *out)
    -> FsStatus
{
	auto length = size > INT_MAX ? INT_MAX : static_cast<unsigned>(size);
	auto count = ::_read(fd, bytes, length);
	if (count < 0)
		return { errno, false };
	*out = static_cast<FsSize>(count);
	return { };
}

extern "C" auto commonlib_fs_write(
    int fd, char const *bytes, FsSize size, FsSize *out) -> FsStatus
{
	auto length = size > INT_MAX ? INT_MAX : static_cast<unsigned>(size);
	auto count = ::_write(fd, bytes, length);
	if (count < 0)
		return { errno, false };
	*out = static_cast<FsSize>(count);
	return { };
}

extern "C" auto commonlib_fs_flush(int fd) -> FsStatus
{
	if (::_commit(fd) < 0)
		return { errno, false };
	return { };
}

extern "C" auto commonlib_fs_seek(
    int fd, long long offset, FsSeek from, unsigned long long *out) -> FsStatus
{
	int const origins[] = { SEEK_SET, SEEK_CUR, SEEK_END };
	auto position = ::_lseeki64(fd, offset, origins[static_cast<int>(from)]);
	if (position < 0)
		return { errno, false };
	*out = static_cast<unsigned long long>(position);
	return { };
}

extern "C" auto commonlib_fs_make_dir(char *path, bool parents) -> FsStatus
{
	WidePath native(path);
	if (native.status.code)
		return native.status;
	if (!parents) {
		if (!::CreateDirectoryW(native.text, nullptr))
			return fs_windows_error();
		return { };
	}
	return fs_make_dirs(
	    native.text, fs_after_root(native.text),
	    [](wchar_t const *prefix) -> FsStatus {
		    if (::CreateDirectoryW(prefix, nullptr))
			    return { };
		    auto error = ::GetLastError();
		    DWORD attributes;
		    auto status = fs_attributes(prefix, attributes);
		    if (!status.code && (attributes & FILE_ATTRIBUTE_DIRECTORY))
			    return { };
		    if (fs_missing(error))
			    error = ERROR_PATH_NOT_FOUND;
		    return fs_windows_error(error);
	    },
	    [](wchar_t ch) { return ch == L'\\'; }, ERROR_PATH_NOT_FOUND);
}

extern "C" auto commonlib_fs_rename(char const *from, char const *to)
    -> FsStatus
{
	WidePath source(from);
	if (source.status.code)
		return source.status;
	WidePath destination(to);
	if (destination.status.code)
		return destination.status;
	if (!::MoveFileExW(
	        source.text, destination.text, MOVEFILE_REPLACE_EXISTING))
		return fs_windows_error();
	return { };
}

extern "C" auto commonlib_fs_rename_no_replace(
    char const *from, char const *to, bool *renamed) -> FsStatus
{
	WidePath source(from);
	if (source.status.code)
		return source.status;
	WidePath destination(to);
	if (destination.status.code)
		return destination.status;
	*renamed = ::MoveFileExW(source.text, destination.text, 0) != 0;
	if (*renamed)
		return { };
	auto error = ::GetLastError();
	if (error == ERROR_ALREADY_EXISTS || error == ERROR_FILE_EXISTS)
		return { };
	return fs_windows_error(error);
}

extern "C" auto commonlib_fs_resolve(
    char const *path, bool canonical, char **out, FsSize *root) -> FsStatus
{
	WidePath native(path);
	if (native.status.code)
		return native.status;

	auto handle = INVALID_HANDLE_VALUE;
	if (canonical) {
		handle = ::CreateFileW(native.text, 0,
		    FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
		    OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
		if (handle == INVALID_HANDLE_VALUE)
			return fs_windows_error();
	}
	auto read_path = [&](wchar_t *buffer, DWORD size) {
		return canonical
		    ? ::GetFinalPathNameByHandleW(
		          handle, buffer, size, FILE_NAME_NORMALIZED)
		    : ::GetFullPathNameW(native.text, size, buffer, nullptr);
	};
	auto capacity = read_path(nullptr, 0);
	auto status = capacity ? FsStatus { } : fs_windows_error();
	auto *wide = capacity
	    ? static_cast<wchar_t *>(malloc(FsSize(capacity) * sizeof(wchar_t)))
	    : nullptr;
	if (capacity && !wide)
		status = { ENOMEM, false };
	if (wide) {
		auto length = read_path(wide, capacity);
		if (!length)
			status = fs_windows_error();
		else if (length >= capacity)
			status = { ENAMETOOLONG, false };
	}
	if (canonical)
		::CloseHandle(handle);
	if (!status.code) {
		auto root_end = fs_after_root(wide);
		auto root_bytes = ::WideCharToMultiByte(CP_UTF8, 0, wide,
		    static_cast<int>(root_end - wide), nullptr, 0, nullptr, nullptr);
		auto bytes = ::WideCharToMultiByte(
		    CP_UTF8, 0, wide, -1, nullptr, 0, nullptr, nullptr);
		if (!bytes || !root_bytes)
			status = fs_windows_error();
		else if (auto *utf8 = static_cast<char *>(malloc(bytes))) {
			if (::WideCharToMultiByte(
			        CP_UTF8, 0, wide, -1, utf8, bytes, nullptr, nullptr)) {
				for (auto *ch = utf8; *ch; ++ch)
					if (*ch == '\\')
						*ch = '/';
				*out = utf8;
				*root = static_cast<FsSize>(root_bytes);
			} else {
				status = fs_windows_error();
				free(utf8);
			}
		} else
			status = { ENOMEM, false };
	}
	free(wide);
	return status;
}

extern "C" auto commonlib_fs_remove(char const *path, bool *removed) -> FsStatus
{
	WidePath native(path);
	if (native.status.code)
		return native.status;

	auto attributes = ::GetFileAttributesW(native.text);
	*removed = false;
	if (attributes != INVALID_FILE_ATTRIBUTES) {
		*removed = (attributes & FILE_ATTRIBUTE_DIRECTORY)
		    ? ::RemoveDirectoryW(native.text) != 0
		    : ::DeleteFileW(native.text) != 0;
		if (*removed)
			return { };
	}
	auto error = ::GetLastError();
	return fs_missing(error) ? FsStatus { } : fs_windows_error(error);
}

extern "C" auto commonlib_fs_exists(char const *path, bool *present) -> FsStatus
{
	WidePath native(path);
	if (native.status.code)
		return native.status;
	DWORD attributes;
	auto status = fs_attributes(native.text, attributes);
	*present = status.code == 0;
	if (status.system_code && fs_missing(static_cast<DWORD>(status.code)))
		return { };
	return status;
}

extern "C" auto commonlib_fs_dir_open(char const *path, void **out) -> FsStatus
{
	WidePath native(path, 2);
	if (native.status.code)
		return native.status;
	DWORD attributes;
	auto status = fs_attributes(native.text, attributes);
	if (status.code)
		return status;
	if (!(attributes & FILE_ATTRIBUTE_DIRECTORY))
		return fs_windows_error(ERROR_DIRECTORY);

	auto *entries = static_cast<FsDirectory *>(malloc(sizeof(FsDirectory)));
	if (!entries)
		return { ENOMEM, false };
	int end = native.length;
	if (native.text[end - 1] != L'\\' && native.text[end - 1] != L':')
		native.text[end++] = L'\\';
	native.text[end++] = L'*';
	native.text[end] = 0;
	entries->search = ::FindFirstFileW(native.text, &entries->entry);
	if (entries->search == INVALID_HANDLE_VALUE) {
		auto error = ::GetLastError();
		if (error != ERROR_FILE_NOT_FOUND) {
			free(entries);
			return fs_windows_error(error);
		}
	}
	entries->first = true;
	*out = entries;
	return { };
}

extern "C" auto commonlib_fs_dir_next(void *handle, char const **name)
    -> FsStatus
{
	auto *entries = static_cast<FsDirectory *>(handle);
	*name = nullptr;
	if (entries->search == INVALID_HANDLE_VALUE)
		return { };
	for (;;) {
		if (!entries->first
		    && !::FindNextFileW(entries->search, &entries->entry)) {
			auto error = ::GetLastError();
			return error == ERROR_NO_MORE_FILES ? FsStatus { }
			                                    : fs_windows_error(error);
		}
		entries->first = false;
		auto *filename = entries->entry.cFileName;
		if (filename[0] == L'.'
		    && (filename[1] == 0 || (filename[1] == L'.' && filename[2] == 0)))
			continue;
		if (!::WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, filename, -1,
		        entries->name, sizeof(entries->name), nullptr, nullptr))
			return fs_windows_error();
		*name = entries->name;
		return { };
	}
}

extern "C" auto commonlib_fs_dir_close(void *handle) -> void
{
	auto *entries = static_cast<FsDirectory *>(handle);
	if (entries->search != INVALID_HANDLE_VALUE)
		::FindClose(entries->search);
	free(entries);
}
#endif
