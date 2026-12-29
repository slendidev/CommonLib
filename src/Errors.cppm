export module CommonLib:Errors;

import :Platform;
import :StringView;
import :Variant;

export {
	namespace CL {

	template<typename... Es> using Error = Variant<Es...>;

	namespace ErrorsV {
	struct HashMapDuplicateKeyError { };
	struct TreeMapDuplicateKeyError { };
	struct InvalidIndex { };
	struct OutOfMemory { };
	struct PoppingEmptyList { };

	struct InvalidFormat { };
	struct MissingFormatArgument { };
	struct UnsupportedFormat { };

	struct WriteFailed { };
	struct WriteNoProgress { };
	struct InvalidWriteCount { };
	struct WriteBufferFull { };
	struct ReadFailed { };
	struct FilesystemFailed {
		char const *operation;
		int code;
		// True for a system-category code, false for a generic errno code.
		bool system_code;
	};
	}

	using Errors = Error<ErrorsV::HashMapDuplicateKeyError,
	    ErrorsV::InvalidIndex, ErrorsV::OutOfMemory, ErrorsV::PoppingEmptyList,
	    ErrorsV::TreeMapDuplicateKeyError, ErrorsV::InvalidFormat,
	    ErrorsV::MissingFormatArgument, ErrorsV::UnsupportedFormat,
	    ErrorsV::WriteFailed, ErrorsV::WriteNoProgress,
	    ErrorsV::InvalidWriteCount, ErrorsV::WriteBufferFull,
	    ErrorsV::ReadFailed, ErrorsV::FilesystemFailed>;

	namespace detail {

	struct PanicFormatter {
		StringView text;
	};

	inline auto format_display(
	    StringView text, PanicFormatter &formatter, StringView) -> void
	{
		formatter.text = text;
	}

	}

	auto format_display(ErrorsV::HashMapDuplicateKeyError const &,
	    auto &formatter, StringView spec)
	{
		return format_display(
		    StringView { "HashMap duplicate key" }, formatter, spec);
	}

	auto format_display(
	    ErrorsV::InvalidIndex const &, auto &formatter, StringView spec)
	{
		return format_display(StringView { "Invalid index" }, formatter, spec);
	}

	auto format_display(ErrorsV::TreeMapDuplicateKeyError const &,
	    auto &formatter, StringView spec)
	{
		return format_display(
		    StringView { "TreeMap duplicate key" }, formatter, spec);
	}

	auto format_display(
	    ErrorsV::OutOfMemory const &, auto &formatter, StringView spec)
	{
		return format_display(StringView { "Out of memory" }, formatter, spec);
	}

	auto format_display(
	    ErrorsV::PoppingEmptyList const &, auto &formatter, StringView spec)
	{
		return format_display(
		    StringView { "Popping empty list" }, formatter, spec);
	}

	auto format_display(
	    ErrorsV::InvalidFormat const &, auto &formatter, StringView spec)
	{
		return format_display(
		    StringView { "Invalid format string" }, formatter, spec);
	}

	auto format_display(ErrorsV::MissingFormatArgument const &, auto &formatter,
	    StringView spec)
	{
		return format_display(
		    StringView { "Missing format argument" }, formatter, spec);
	}

	auto format_display(
	    ErrorsV::UnsupportedFormat const &, auto &formatter, StringView spec)
	{
		return format_display(
		    StringView { "Unsupported format specifier or value" }, formatter,
		    spec);
	}

	auto format_display(
	    ErrorsV::WriteFailed const &, auto &formatter, StringView spec)
	{
		return format_display(StringView { "Write failed" }, formatter, spec);
	}

	auto format_display(
	    ErrorsV::WriteNoProgress const &, auto &formatter, StringView spec)
	{
		return format_display(
		    StringView { "Writer made no progress" }, formatter, spec);
	}

	auto format_display(
	    ErrorsV::InvalidWriteCount const &, auto &formatter, StringView spec)
	{
		return format_display(
		    StringView { "Writer reported an invalid byte count" }, formatter,
		    spec);
	}

	auto format_display(
	    ErrorsV::WriteBufferFull const &, auto &formatter, StringView spec)
	{
		return format_display(
		    StringView { "Writer buffer is full" }, formatter, spec);
	}

	auto format_display(
	    ErrorsV::ReadFailed const &, auto &formatter, StringView spec)
	{
		return format_display(StringView { "Read failed" }, formatter, spec);
	}

	auto format_display(ErrorsV::FilesystemFailed const &error, auto &formatter,
	    StringView spec)
	{
		return format_display(StringView { error.operation }, formatter, spec);
	}

	auto format_display(Errors const &error, auto &formatter, StringView spec)
	{
		return error.visit([&](auto const &value) {
			return format_display(value, formatter, spec);
		});
	}

	template<typename E> [[noreturn]] auto panic_error(E const &error) -> void
	{
		detail::PanicFormatter formatter;
		format_display(error, formatter, StringView { });
		panic(formatter.text.data());
	}

	}
}
