module;

#include <new>

export module CommonLib:FixedStringWriter;

import :Errors;
import :FixedString;
import :Result;
import :Span;
import :StringView;
import :Types;
import :Writer;

export {
	namespace CL {

	template<usize Capacity> struct FixedStringWriter {
		constexpr auto flush() -> Result<void, WriteError>
		{
			return Result<void, WriteError>::Ok();
		}

		constexpr auto write(Span<char const> bytes)
		    -> Result<usize, WriteError>
		{
			if (bytes.size() > m_data.capacity() - m_data.size()) {
				return Result<usize, WriteError>::Err(
				    ErrorsV::WriteBufferFull { });
			}

			m_data.append(StringView { bytes.data(), bytes.size() });
			return Result<usize, WriteError>::Ok(bytes.size());
		}

		constexpr auto view() const -> StringView { return m_data.view(); }

		constexpr auto to_string() const -> FixedString<Capacity>
		{
			return m_data;
		}

	private:
		FixedString<Capacity> m_data;
	};

	}
}
