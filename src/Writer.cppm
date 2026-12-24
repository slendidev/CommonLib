module;

#include <new>

export module CommonLib:Writer;

import :Errors;
import :Result;
import :Span;
import :Types;
import :TypeTraits;

export {
	namespace CL {

	using WriteError = Errors;

	template<typename W>
	concept Writer = requires(W &writer, Span<char const> bytes) {
		{ writer.write(bytes) } -> SameAs<Result<usize, WriteError>>;
		{ writer.flush() } -> SameAs<Result<void, WriteError>>;
	};

	struct WriterRef {
		auto emit(char const *data, usize size) -> Result<void, WriteError>
		{
			return write_all(Span<char const> { data, size });
		}

		template<Writer W>
		requires(!SameAs<W, WriterRef>) WriterRef(W &writer)
		    : m_writer { &writer }
		    , m_write { [](void *ptr, Span<char const> bytes) {
			    return static_cast<W *>(ptr)->write(bytes);
			} }
		    , m_flush { [](void *ptr) {
			    return static_cast<W *>(ptr)->flush();
			} }
		{
		}

		auto write(Span<char const> bytes) -> Result<usize, WriteError>
		{
			return m_write(m_writer, bytes);
		}

		auto write_all(Span<char const> bytes) -> Result<void, WriteError>
		{
			usize offset { };

			while (offset < bytes.size()) {
				auto result { write(Span<char const> {
					bytes.data() + offset, bytes.size() - offset }) };
				if (result.is_err())
					return Result<void, WriteError>::Err(result.unwrap_err());

				auto count { result.unwrap() };
				if (count == 0)
					return Result<void, WriteError>::Err(
					    ErrorsV::WriteNoProgress { });
				if (count > bytes.size() - offset)
					return Result<void, WriteError>::Err(
					    ErrorsV::InvalidWriteCount { });

				offset += count;
			}

			return Result<void, WriteError>::Ok();
		}

		auto flush() -> Result<void, WriteError> { return m_flush(m_writer); }

	private:
		void *m_writer;
		Result<usize, WriteError> (*m_write)(void *, Span<char const>);
		Result<void, WriteError> (*m_flush)(void *);
	};

	}
}
