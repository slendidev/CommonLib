module;

#include <compare>

export module CommonLib:StringOps;

import :Iterator;
import :Option;
import :Span;
import :TypeTraits;
import :Types;

export {
	namespace CL {

	constexpr auto to_lower(char value) -> char
	{
		return value >= 'A' && value <= 'Z'
		    ? static_cast<char>(value + ('a' - 'A'))
		    : value;
	}

	constexpr auto to_upper(char value) -> char
	{
		return value >= 'a' && value <= 'z'
		    ? static_cast<char>(value - ('a' - 'A'))
		    : value;
	}

	template<typename CharTypeT> struct BaseStringView;

	namespace detail {

	template<typename T>
	concept StringLike = requires(T const &value) {
		value.data();
		value.size();
	};

	template<typename CharTypeT>
	struct StringSplitIter : Iterator<StringSplitIter<CharTypeT>> {
		using View = BaseStringView<CharTypeT>;

		constexpr StringSplitIter(View text, View separator)
		    : m_text(text)
		    , m_separator(separator)
		{
		}

		constexpr StringSplitIter(View text, CharTypeT separator)
		    : m_text(text)
		    , m_character(separator)
		{
		}

		constexpr auto next() -> Option<View>
		{
			if (m_finished)
				return { };
			if (!m_character && m_separator.is_empty())
				return next_rune();

			usize const width = m_character ? 1 : m_separator.size();
			usize const start = m_offset;
			while (width <= m_text.size() - m_offset) {
				if (matches_separator()) {
					auto field = m_text.substring(start, m_offset - start);
					m_offset += width;
					return field;
				}
				++m_offset;
			}

			m_finished = true;
			return m_text.substring(start);
		}

	private:
		constexpr auto matches_separator() const -> bool
		{
			auto const *data = m_text.data() + m_offset;
			if (m_character) {
				return View::sequence_length(View::byte(*m_character)) == 1
				    && *data == *m_character;
			}

			for (usize i = 0; i < m_separator.size(); ++i) {
				if (data[i] != m_separator.data()[i])
					return false;
			}
			return true;
		}

		constexpr auto next_rune() -> Option<View>
		{
			if (!m_emitted_leading_empty) {
				m_emitted_leading_empty = true;
				return View { };
			}

			if (m_offset == m_text.size()) {
				m_finished = true;
				return View { };
			}

			usize const width
			    = View::sequence_length(View::byte(m_text.data()[m_offset]));
			auto rune = m_text.substring(m_offset, width);
			m_offset += width;
			return rune;
		}

		View m_text;
		View m_separator;
		Option<CharTypeT> m_character;
		usize m_offset { };
		bool m_emitted_leading_empty { };
		bool m_finished { };
	};

	template<typename CharTypeT>
	struct StringLinesIter : Iterator<StringLinesIter<CharTypeT>> {
		using View = BaseStringView<CharTypeT>;

		constexpr explicit StringLinesIter(View text)
		    : m_text(text)
		{
		}

		constexpr auto next() -> Option<View>
		{
			if (m_offset == m_text.size())
				return { };

			usize const start = m_offset;
			while (m_offset < m_text.size() && m_text.data()[m_offset] != '\n')
				++m_offset;

			usize end = m_offset;
			if (m_offset < m_text.size()) {
				++m_offset;
				if (end > start && m_text.data()[end - 1] == '\r')
					--end;
			}

			return m_text.substring(start, end - start);
		}

	private:
		View m_text;
		usize m_offset { };
	};

	template<class Derived, typename CharTypeT> struct StringViewOps {
		constexpr auto self() -> Derived &
		{
			return static_cast<Derived &>(*this);
		}
		constexpr auto self() const -> Derived const &
		{
			return static_cast<Derived const &>(*this);
		}

		/// @brief Check if the string is empty.
		/// @return True if the string is empty, false otherwise.
		constexpr auto is_empty() const -> bool { return self().size() == 0; }

		/// @brief Borrow the string contents as a read-only span of bytes.
		constexpr auto as_bytes() const & -> Span<CharTypeT const>
		{
			return Span<CharTypeT const>(self().data(), self().size());
		}

		auto as_bytes() const &&
		requires(!IsSameV<Derived, BaseStringView<CharTypeT>>) = delete;

		/// @brief Get a string view of the string.
		/// @return A string view of the string.
		constexpr auto view() const -> BaseStringView<CharTypeT>
		{
			return { self().data(), self().size() };
		}

		/// @brief Split on a substring, preserving empty fields.
		/// An empty separator splits at UTF-8 rune boundaries and emits an
		/// empty field at either end. The iterator borrows the text and
		/// separator.
		constexpr auto split(BaseStringView<CharTypeT> separator)
		    const & -> StringSplitIter<CharTypeT>
		{
			return { view(), separator };
		}

		auto split(BaseStringView<CharTypeT>) const &&
		requires(!IsSameV<Derived, BaseStringView<CharTypeT>>) = delete;

		/// @brief Split on an ASCII character, preserving empty fields.
		constexpr auto split(
		    CharTypeT separator) const & -> StringSplitIter<CharTypeT>
		{
			return { view(), separator };
		}

		auto split(CharTypeT) const &&
		requires(!IsSameV<Derived, BaseStringView<CharTypeT>>) = delete;

		/// @brief Iterate lines separated by LF or CRLF, omitting terminators.
		/// A final terminator does not produce an extra empty line.
		constexpr auto lines() const & -> StringLinesIter<CharTypeT>
		{
			return StringLinesIter<CharTypeT>(view());
		}

		auto lines() const &&
		requires(!IsSameV<Derived, BaseStringView<CharTypeT>>) = delete;

		/// @brief Check if the string starts with the specified prefix.
		/// @param prefix The prefix to check for.
		/// @return True if the string starts with the specified prefix, false
		/// otherwise.
		template<StringLike Other>
		constexpr auto starts_with(Other const &prefix) const -> bool
		{
			if (prefix.size() > self().size())
				return false;

			for (usize i { }; i < prefix.size(); ++i) {
				if (self().data()[i] != prefix.data()[i])
					return false;
			}

			return true;
		}

		/// @brief Check if the string ends with the specified suffix.
		/// @param suffix The suffix to check for.
		/// @return True if the string ends with the specified suffix, false
		/// otherwise.
		template<StringLike Other>
		constexpr auto ends_with(Other const &suffix) const -> bool
		{
			if (suffix.size() > self().size())
				return false;

			usize offset = self().size() - suffix.size();

			for (usize i { }; i < suffix.size(); ++i) {
				if (self().data()[offset + i] != suffix.data()[i])
					return false;
			}

			return true;
		}

		/// @brief Find the first occurrence of the specified substring in the
		/// string.
		/// @param needle The substring to find.
		/// @return The index of the first occurrence of the substring in the
		/// string, or npos if the substring was not found.
		template<StringLike Other>
		constexpr auto find(Other const &needle) const -> usize
		{
			if (needle.size() == 0)
				return 0;

			if (needle.size() > self().size())
				return npos;

			for (usize i { }; i <= self().size() - needle.size(); ++i) {
				bool found = true;

				for (usize j { }; j < needle.size(); ++j) {
					if (self().data()[i + j] != needle.data()[j]) {
						found = false;
						break;
					}
				}

				if (found)
					return i;
			}

			return npos;
		}

		/// @brief Check if the string contains the specified substring.
		/// @param needle The substring to check for.
		/// @return True if the string contains the specified substring, false
		/// otherwise.
		template<StringLike Other>
		constexpr auto contains(Other const &needle) const -> bool
		{
			return find(needle) != npos;
		}

		/// @brief Get a substring view of the string.
		/// @param start The starting index of the substring.
		/// @param count The number of characters in the substring.
		/// @return A BaseStringView into the string.
		constexpr auto substring(usize start, usize count) const
		    -> BaseStringView<CharTypeT>
		{
			if (start >= self().size())
				return { };

			if (start + count > self().size())
				count = self().size() - start;

			return BaseStringView<CharTypeT>(self().data() + start, count);
		}

		/// @brief Get a substring view of the string.
		/// @param start The starting index of the substring.
		/// @return A BaseStringView into the string.
		constexpr auto substring(usize start) const -> BaseStringView<CharTypeT>
		{
			if (start >= self().size())
				return { };

			return BaseStringView<CharTypeT>(
			    self().data() + start, self().size() - start);
		}

		/// @brief Check if the string is equal to another string-like value.
		/// @param other The string-like value to compare against.
		/// @return True if the strings are equal, false otherwise.
		template<StringLike Other>
		constexpr auto operator==(Other const &other) const -> bool
		{
			if (self().size() != other.size())
				return false;

			for (usize i { }; i < self().size(); ++i) {
				if (self().data()[i] != other.data()[i])
					return false;
			}

			return true;
		}

		constexpr auto operator==(CharTypeT const *other) const -> bool
		{
			return *this == BaseStringView<CharTypeT>(other);
		}

		constexpr auto operator<=>(CharTypeT const *other) const
		    -> std::strong_ordering
		{
			return compare(self(), BaseStringView<CharTypeT>(other));
		}

		template<typename OtherDerived, typename OtherCharT>
		constexpr auto operator<=>(
		    StringViewOps<OtherDerived, OtherCharT> const &other) const
		    -> std::strong_ordering
		{
			return compare(self(), other.self());
		}

		template<StringLike Other, typename Self>
		constexpr auto operator<=>(this Self const &self, Other const &other)
		    -> std::strong_ordering
		{
			return compare(self, other);
		}

		template<StringLike Self, StringLike Other>
		static constexpr auto compare(Self const &self, Other const &other)
		    -> std::strong_ordering
		{
			usize length {
				self.size() < other.size() ? self.size() : other.size(),
			};
			for (usize i { }; i < length; ++i) {
				if constexpr (IsSameV<CharTypeT, char>
				    && IsSameV<RemoveConstRef<decltype(other.data()[i])>,
				        char>) {
					auto lhs { static_cast<unsigned char>(self.data()[i]) };
					auto rhs { static_cast<unsigned char>(other.data()[i]) };
					if (lhs != rhs)
						return lhs <=> rhs;
				} else {
					if (self.data()[i] < other.data()[i])
						return std::strong_ordering::less;
					if (self.data()[i] > other.data()[i])
						return std::strong_ordering::greater;
				}
			}

			return self.size() <=> other.size();
		}

		template<StringLike Other>
		requires(IsSameV<CharTypeT, char>)
		constexpr auto equals_ignore_case(Other const &other) const -> bool
		{
			if (self().size() != other.size())
				return false;

			for (usize i { }; i < self().size(); ++i) {
				if (CL::to_lower(self().data()[i])
				    != CL::to_lower(other.data()[i]))
					return false;
			}

			return true;
		}

		/// @brief Check if the string is not equal to another string-like
		/// value.
		/// @param other The string-like value to compare against.
		/// @return True if the strings are not equal, false otherwise.
		template<StringLike Other>
		constexpr auto operator!=(Other const &other) const -> bool
		{
			return !(*this == other);
		}

		static constexpr usize npos = static_cast<usize>(-1);
	};

	template<class Derived, typename CharTypeT>
	struct StringOps : StringViewOps<Derived, CharTypeT> {
		/// @brief Get a span over the string contents.
		/// @return A span over the string contents.
		constexpr auto span() -> Span<CharTypeT>
		{
			return Span<CharTypeT>(this->self().data(), this->self().size());
		}

		/// @brief Get a span over the string contents.
		/// @return A span over the string contents.
		constexpr auto span() const -> Span<CharTypeT const>
		{
			return Span<CharTypeT const>(
			    this->self().data(), this->self().size());
		}

		/// @brief Get a span over the first characters of the string.
		/// @param length The number of characters to include.
		/// @return A span over the requested prefix.
		constexpr auto span(usize length) -> Span<CharTypeT>
		{
			return span(0, length);
		}

		/// @brief Get a span over the first characters of the string.
		/// @param length The number of characters to include.
		/// @return A span over the requested prefix.
		constexpr auto span(usize length) const -> Span<CharTypeT const>
		{
			return span(0, length);
		}

		/// @brief Get a span over a subrange of the string.
		/// @param start The starting index of the span.
		/// @param length The number of characters to include.
		/// @return A span over the requested subrange.
		constexpr auto span(usize start, usize length) -> Span<CharTypeT>
		{
			if (start >= this->self().size())
				return Span<CharTypeT>(this->self().data(), 0);

			if (start + length > this->self().size())
				length = this->self().size() - start;

			return Span<CharTypeT>(this->self().data() + start, length);
		}

		/// @brief Get a span over a subrange of the string.
		/// @param start The starting index of the span.
		/// @param length The number of characters to include.
		/// @return A span over the requested subrange.
		constexpr auto span(usize start, usize length) const
		    -> Span<CharTypeT const>
		{
			if (start >= this->self().size())
				return Span<CharTypeT const>(this->self().data(), 0);

			if (start + length > this->self().size())
				length = this->self().size() - start;

			return Span<CharTypeT const>(this->self().data() + start, length);
		}
	};

	} // namespace detail

	}
}
