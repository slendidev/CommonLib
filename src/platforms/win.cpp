#define WIN32_LEAN_AND_MEAN
#if COMMONLIB_ENABLE_HOSTED && !defined(_WIN32_WINNT)
#	define _WIN32_WINNT 0x0602
#endif
#if COMMONLIB_ENABLE_HOSTED
#	include <cstddef>
#endif
#include <cstring>
#include <windows.h>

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
