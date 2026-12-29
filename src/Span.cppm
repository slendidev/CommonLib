export module CommonLib:Span;

import :Iterator;
import :Option;
import :Platform;
import :Types;

export {
	namespace CL {

	template<typename T> struct SpanChunksExact;

	/// @brief A non-owning view over a contiguous sequence of elements, similar
	/// to std::span in C++20.
	/// @tparam T The type of elements in the span.
	template<typename T> struct Span {
		struct Iter : Iterator<Iter> {
			T *current { nullptr };
			T *limit { nullptr };

			auto next() -> Option<T &>
			{
				if (current == limit)
					return { };

				return *current++;
			}

			auto next_back() -> Option<T &>
			{
				if (current == limit)
					return { };

				--limit;
				return *limit;
			}
		};

		struct ConstIter : Iterator<ConstIter> {
			T const *current { nullptr };
			T const *limit { nullptr };

			auto next() -> Option<T const &>
			{
				if (current == limit)
					return { };

				return *current++;
			}

			auto next_back() -> Option<T const &>
			{
				if (current == limit)
					return { };

				--limit;
				return *limit;
			}
		};

		constexpr Span() = default;

		constexpr explicit Span(T *data, usize size)
		    : m_data { data }
		    , m_size { size }
		{
		}
		Span(Span const &) = default;
		Span(Span &&) noexcept = default;
		auto operator=(Span const &) -> Span & = default;
		auto operator=(Span &&) noexcept -> Span & = default;
		~Span() = default;

		/// @brief Returns a pointer to the underlying data of the span.
		/// @return A pointer to the first element in the span.
		constexpr auto data() -> T * { return m_data; }
		/// @brief Returns a pointer to the underlying data of the span.
		/// @return A pointer to the first element in the span.
		constexpr auto data() const -> T const * { return m_data; }

		/// @brief Returns the number of elements in the span.
		/// @return The number of elements in the span.
		constexpr auto size() -> usize { return m_size; }
		/// @brief Returns the number of elements in the span.
		/// @return The number of elements in the span.
		constexpr auto size() const -> usize { return m_size; }

		/// @brief Checks if the span is empty (i.e., contains no elements).
		/// @return true if the span is empty, false otherwise.
		constexpr auto empty() const -> bool { return m_size == 0; }

		/// @brief Returns an iterator to the beginning of the span.
		/// @return An iterator to the first element in the span.
		auto iter() -> Iter
		{
			return Iter { .current = m_data, .limit = m_data + m_size };
		}
		/// @brief Returns a constant iterator to the beginning of the span.
		/// @return A constant iterator to the first element in the span.
		auto iter() const -> ConstIter
		{
			return ConstIter { .current = m_data, .limit = m_data + m_size };
		}

		/// @brief Iterate over non-overlapping spans of exactly count elements.
		/// count must be positive. The trailing span is available via
		/// remainder().
		constexpr auto chunks_exact(usize count)
		{
			return SpanChunksExact<T>(*this, count);
		}

		constexpr auto chunks_exact(usize count) const
		{
			return SpanChunksExact<T const>(
			    Span<T const>(m_data, m_size), count);
		}

		constexpr auto operator[](usize index) -> T & { return m_data[index]; }
		constexpr auto operator[](usize index) const -> T const &
		{
			return m_data[index];
		}

	private:
		T *m_data { nullptr };
		usize m_size { };
	};

	template<typename T> struct SpanChunksExact : Iterator<SpanChunksExact<T>> {
		constexpr SpanChunksExact(Span<T> span, usize count)
		    : m_data { span.data() }
		    , m_count { count }
		{
			if (count == 0)
				panic("chunks_exact requires a positive chunk size");

			auto tail_size = span.size() % count;
			m_back = span.size() - tail_size;
			m_remainder = Span<T>(m_data + m_back, tail_size);
		}

		constexpr auto next() -> Option<Span<T>>
		{
			if (m_front == m_back)
				return { };

			auto offset = m_front;
			m_front += m_count;
			return Span<T>(m_data + offset, m_count);
		}

		constexpr auto next_back() -> Option<Span<T>>
		{
			if (m_front == m_back)
				return { };

			m_back -= m_count;
			return Span<T>(m_data + m_back, m_count);
		}

		constexpr auto remainder() const -> Span<T> { return m_remainder; }

	private:
		T *m_data;
		usize m_count;
		usize m_front { };
		usize m_back { };
		Span<T> m_remainder;
	};

	}
}
