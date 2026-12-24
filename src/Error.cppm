export module CommonLib:Error;

export import :Errors;

import :Format;
import :Result;
import :String;
import :TypeTraits;
import :UtilityBase;

export {
	namespace CL {

	struct ErasedError {
		ErasedError() = default;
		ErasedError(String message)
		    : m_message { move(message) }
		{
		}

		ErasedError(StringView const message)
		    : m_message { message }
		{
		}

		ErasedError(char const *message)
		    : m_message { message }
		{
		}

		static auto msg(StringView const message) -> ErasedError
		{
			return ErasedError(message);
		}

		template<typename E> static auto from(E &&error) -> ErasedError;

		constexpr auto message() const -> StringView
		{
			return m_message.view();
		}

	private:
		String m_message;
	};

	template<typename E> auto ErasedError::from(E &&error) -> ErasedError
	{
		if constexpr (IsSameV<RemoveConstRef<E>, ErasedError>)
			return forward<E>(error);
		else
			return ErasedError(CL::format("{}", error));
	}

	inline auto format_display(ErasedError const &error, Formatter &formatter,
	    StringView spec) -> FormatResult
	{
		return format_display(error.message(), formatter, spec);
	}

	template<typename T> using Fallible = Result<T, ErasedError>;

	}
}
