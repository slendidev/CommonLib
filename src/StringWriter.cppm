module;

#include <new>

export module CommonLib:StringWriter;

import :ArrayList;
import :Errors;
import :Result;
import :Span;
import :String;
import :StringView;
import :Types;
import :Writer;

export {
	namespace CL {

	struct StringWriter {
		constexpr auto flush() -> Result<void, WriteError>
		{
			return Result<void, WriteError>::Ok();
		}

		constexpr auto write(Span<char const> bytes)
		    -> Result<usize, WriteError>
		{
			if (bytes.size() > static_cast<usize>(-1) - m_data.size())
				return Result<usize, WriteError>::Err(ErrorsV::OutOfMemory { });

			usize size { m_data.size() };
			usize wanted { size + bytes.size() };
			usize source_offset { size };
			if (wanted > m_data.capacity()) {
				for (usize i { }; i < size; ++i) {
					if (bytes.data() == m_data.data() + i) {
						source_offset = i;
						break;
					}
				}
			}

			auto result { m_data.reserve(wanted) };
			if (result.is_err())
				return Result<usize, WriteError>::Err(result.unwrap_err());

			if (source_offset != size)
				bytes = Span<char const> { m_data.data() + source_offset,
					bytes.size() };

			for (usize i { }; i < bytes.size(); ++i)
				m_data.push(bytes[i]);

			return Result<usize, WriteError>::Ok(bytes.size());
		}

		constexpr auto view() const -> StringView
		{
			return StringView(m_data.data(), m_data.size());
		}

		constexpr auto to_string() const -> Result<String, Errors>
		{
			return String::make(view());
		}

	private:
		ArrayList<char> m_data;
	};

	}
}
