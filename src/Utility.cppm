export module CommonLib:Utility;

import :String;
import :StringView;
import :TypeTraits;
import :Types;
export import :UtilityBase;

export {
	namespace CL {

	template<typename CharTypeT> struct BaseString;
	template<typename CharTypeT> struct BaseStringView;

	namespace detail::adl {

	constexpr auto hash_string(BaseStringView<char> const) -> usize;
	auto to_display_string(BaseStringView<char> const) -> BaseString<char>;
	auto to_display_string(char const *) -> BaseString<char>;

	auto to_debug_string(BaseStringView<char> const) -> BaseString<char>;
	auto to_debug_string(char const *) -> BaseString<char>;

	auto to_hash(BaseStringView<char> const) -> usize;
	auto to_hash(char const *) -> usize;

	template<typename T>
	requires requires(T const &value) { value.view(); }
	constexpr auto to_display_string(T const &value)
	{
		return to_display_string(value.view());
	}

	template<typename T>
	requires requires(T const &value) { value.view(); }
	constexpr auto to_debug_string(T const &value)
	{
		return to_debug_string(value.view());
	}

	template<typename T>
	requires requires(T const &value) { value.view(); }
	constexpr auto to_hash(T const &value) -> usize
	{
		return to_hash(value.view());
	}

	template<typename T>
	requires(IsIntegralV<RemoveConstRef<T>>)
	constexpr auto to_hash(T value) -> usize
	{
		return static_cast<usize>(value);
	}

	}

	inline constexpr struct ToDisplayStringFn {
		template<typename T>
		constexpr auto operator()(T &&value) const -> decltype(auto)
		{
			using detail::adl::to_display_string;
			return to_display_string(forward<T>(value));
		}
	} to_display_string { };

	inline constexpr struct ToDebugStringFn {
		template<typename T>
		constexpr auto operator()(T &&value) const -> decltype(auto)
		{
			using detail::adl::to_debug_string;
			return to_debug_string(forward<T>(value));
		}
	} to_debug_string { };

	inline constexpr struct ToHashFn {
		template<typename T>
		constexpr auto operator()(T &&value) const -> decltype(auto)
		{
			using detail::adl::to_hash;
			return to_hash(forward<T>(value));
		}
	} to_hash { };

	}

	namespace Literals {

#if defined(__SIZEOF_LONG_DOUBLE__) && !defined(COMMONLIB_NO_LONG_DOUBLE)
#	define DEFINE_FLOAT_LITERAL(name, suffix) \
		constexpr auto operator""_##suffix(long double n) \
		{ \
			return as_##name(n); \
		}
#else
#	define DEFINE_FLOAT_LITERAL(name, suffix)
#endif

#define DEFINE_CONVERSION(factor, name, suffix) \
	template<typename T> constexpr auto as_##name(T n) \
	{ \
		return n * factor##ULL; \
	} \
	template<typename T = void> struct name { \
		constexpr auto operator()(const T &n) const { return as_##name(n); } \
	}; \
	template<> struct name<void> { \
		template<typename T> constexpr auto operator()(const T &n) const \
		{ \
			return as_##name(n); \
		} \
	}; \
	constexpr auto operator""_##suffix(unsigned long long n) \
	{ \
		return as_##name(n); \
	} \
	DEFINE_FLOAT_LITERAL(name, suffix)

	DEFINE_CONVERSION(1'000, kilobytes, kb)
	DEFINE_CONVERSION(1'000'000, megabytes, mb)
	DEFINE_CONVERSION(1'000'000'000, gigabytes, gb)
	DEFINE_CONVERSION(1'000'000'000'000, terabytes, tb)
	DEFINE_CONVERSION(1'000'000'000'000'000, petabytes, pb)
	DEFINE_CONVERSION(1'000'000'000'000'000'000, exabytes, eb)

	DEFINE_CONVERSION(1'024, kibibytes, kib)
	DEFINE_CONVERSION(1'048'576, mebibytes, mib)
	DEFINE_CONVERSION(1'073'741'824, gibibytes, gib)
	DEFINE_CONVERSION(1'099'511'627'776, tebibytes, tib)
	DEFINE_CONVERSION(1'125'899'906'842'624, pebibytes, pib)
	DEFINE_CONVERSION(1'152'921'504'606'846'976, exbibytes, eib)

#undef DEFINE_CONVERSION
#undef DEFINE_FLOAT_LITERAL
	}
}

export constexpr auto CL::detail::adl::hash_string(StringView const value)
    -> usize
{
	usize hash { 14695981039346656037ull };

	for (usize i { }; i < value.size(); ++i) {
		hash ^= static_cast<unsigned char>(value.data()[i]);
		hash *= 1099511628211ull;
	}

	return hash;
}

export inline auto CL::detail::adl::to_display_string(StringView const value)
    -> String
{
	return String(value);
}

export inline auto CL::detail::adl::to_display_string(char const *value)
    -> String
{
	return String(value);
}

export inline auto CL::detail::adl::to_debug_string(StringView const value)
    -> String
{
	return String(value);
}

export inline auto CL::detail::adl::to_debug_string(char const *value) -> String
{
	return String(value);
}

export inline auto CL::detail::adl::to_hash(StringView const value) -> usize
{
	return hash_string(value);
}

export inline auto CL::detail::adl::to_hash(char const *value) -> usize
{
	return hash_string(StringView(value));
}
