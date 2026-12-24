export module CommonLib:Stdio;

import :Errors;
import :Reader;
import :Result;
import :Span;
import :Sync;
import :Types;
import :Writer;

extern "C" bool commonlib_platform_read_stdin(
    char *data, usize size, usize *count);
extern "C" bool commonlib_platform_write_standard(
    bool error, char const *data, usize size, usize *count);

namespace CL::detail {

enum class Stream { Input, Output, Error };

inline auto stream_lock(Stream stream) -> Mutex &
{
	static Mutex mutexes[3];
	return mutexes[static_cast<usize>(stream)];
}

template<bool Input, bool Locked = false> class StandardStream {
public:
	explicit StandardStream(Stream stream)
	    : m_stream { stream }
	{
		if constexpr (Locked)
			stream_lock(m_stream).lock();
	}

	StandardStream(StandardStream const &)
	requires(!Locked) = default;
	auto operator=(StandardStream const &) -> StandardStream &
	requires(!Locked) = default;

	~StandardStream()
	requires(!Locked) = default;

	~StandardStream()
	requires(Locked)
	{
		stream_lock(m_stream).unlock();
	}

	// Use the guard for I/O until it releases this non-recursive lock.
	[[nodiscard]] auto lock() const -> StandardStream<Input, true>
	requires(!Locked)
	{
		return StandardStream<Input, true> { m_stream };
	}

	// A successful zero-byte read on a nonempty buffer indicates EOF.
	auto read(Span<char> bytes) const -> Result<usize, ReadError>
	requires(Input)
	{
		using ReadResult = Result<usize, ReadError>;
		if (bytes.size() == 0)
			return ReadResult::Ok(0);

		if constexpr (!Locked) {
			auto guard { lock() };
			return guard.read(bytes);
		} else {
			usize count { };
			if (!commonlib_platform_read_stdin(
			        bytes.data(), bytes.size(), &count))
				return ReadResult::Err(ErrorsV::ReadFailed { });
			return ReadResult::Ok(count);
		}
	}

	auto write(Span<char const> bytes) const -> Result<usize, WriteError>
	requires(!Input)
	{
		using WriteResult = Result<usize, WriteError>;
		if (bytes.size() == 0)
			return WriteResult::Ok(0);

		if constexpr (!Locked) {
			auto guard { lock() };
			return guard.write(bytes);
		} else {
			usize count { };
			if (!commonlib_platform_write_standard(m_stream == Stream::Error,
			        bytes.data(), bytes.size(), &count)
			    || count == 0)
				return WriteResult::Err(ErrorsV::WriteFailed { });
			return WriteResult::Ok(count);
		}
	}

	// Native writes are unbuffered. Synchronize with any in-flight write.
	auto flush() const -> Result<void, WriteError>
	requires(!Input)
	{
		if constexpr (!Locked) {
			auto guard { lock() };
			return guard.flush();
		}
		return Result<void, WriteError>::Ok();
	}

private:
	Stream m_stream;
};

}

export namespace CL {

using Stdin = detail::StandardStream<true>;
using Stdout = detail::StandardStream<false>;
using Stderr = Stdout;

inline auto standard_input() -> Stdin
{
	return Stdin { detail::Stream::Input };
}
inline auto standard_output() -> Stdout
{
	return Stdout { detail::Stream::Output };
}
inline auto standard_error() -> Stderr
{
	return Stderr { detail::Stream::Error };
}

}
