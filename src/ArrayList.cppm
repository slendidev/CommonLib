module;

#include <memory>
#include <new>

export module CommonLib:ArrayList;

import :Errors;
import :InitializerList;
import :Iterator;
import :Option;
import :Platform;
import :Result;
import :Span;
import :Types;
import :UtilityBase;

export {
	namespace CL {

	/// @brief A dynamic array of elements of type T.
	/// @tparam T The type of the elements in the array list.
	template<typename T> struct ArrayList {
		struct Iter : Iterator<Iter> {
			T *current;
			T *limit;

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

				limit--;
				return *limit;
			}
		};

		struct ConstIter : Iterator<ConstIter> {
			T const *current;
			T const *limit;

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

				limit--;
				return *limit;
			}
		};

		constexpr ArrayList() = default;

		constexpr ArrayList(ArrayList const &other)
		{
			auto result { make(other) };
			if (result.is_err())
				panic_error(result.unwrap_err());

			*this = move(result.unwrap());
		}

		constexpr ArrayList(ArrayList &&other)
		    : m_data { other.m_data }
		    , m_size { other.m_size }
		    , m_capacity { other.m_capacity }
		{
			other.m_data = nullptr;
			other.m_size = 0;
			other.m_capacity = 0;
		}

		ArrayList(InitializerList<T> init)
		{
			auto result { make(init) };
			if (result.is_err())
				panic_error(result.unwrap_err());

			*this = move(result.unwrap());
		}

		static constexpr auto make() -> Result<ArrayList, Errors>
		{
			return Result<ArrayList, Errors>::Ok(ArrayList { });
		}

		static constexpr auto make(usize capacity) -> Result<ArrayList, Errors>
		{
			ArrayList list { };
			auto reserve_result { list.reserve(capacity) };
			if (reserve_result.is_err())
				return Result<ArrayList, Errors>::Err(
				    reserve_result.unwrap_err());

			return Result<ArrayList, Errors>::Ok(move(list));
		}

		static constexpr auto make(ArrayList const &other)
		    -> Result<ArrayList, Errors>
		{
			ArrayList list { };
			auto reserve_result { list.reserve(other.m_size) };
			if (reserve_result.is_err())
				return Result<ArrayList, Errors>::Err(
				    reserve_result.unwrap_err());

			for (usize i = 0; i < other.m_size; ++i)
				list.emplace(other.m_data[i]);

			return Result<ArrayList, Errors>::Ok(move(list));
		}

		static constexpr auto make(InitializerList<T> init)
		    -> Result<ArrayList, Errors>
		{
			ArrayList list { };
			auto reserve_result { list.reserve(init.size()) };
			if (reserve_result.is_err())
				return Result<ArrayList, Errors>::Err(
				    reserve_result.unwrap_err());

			for (auto const &value : init)
				list.emplace(value);

			return Result<ArrayList, Errors>::Ok(move(list));
		}

		constexpr ~ArrayList()
		{
			clear();
			deallocate(m_data, m_capacity);
		}

		constexpr auto operator=(ArrayList const &other) -> ArrayList &
		{
			if (this == &other)
				return *this;

			clear();
			auto reserve_result { reserve(other.m_size) };
			if (reserve_result.is_err())
				panic_error(reserve_result.unwrap_err());

			for (usize i = 0; i < other.m_size; ++i)
				emplace(other.m_data[i]);

			return *this;
		}

		constexpr auto operator=(ArrayList &&other) -> ArrayList &
		{
			if (this == &other)
				return *this;

			clear();
			deallocate(m_data, m_capacity);

			m_data = other.m_data;
			m_size = other.m_size;
			m_capacity = other.m_capacity;

			other.m_data = nullptr;
			other.m_size = 0;
			other.m_capacity = 0;

			return *this;
		}

		/// @brief Get an iterator over the elements in the array list.
		/// @return An iterator over the elements in the array list.
		auto iter() -> Iter
		{
			return Iter {
				.current = m_data,
				.limit = m_data + m_size,
			};
		}

		/// @brief Get an iterator over the elements in the array list.
		/// @return An iterator over the elements in the array list.
		auto iter() const -> ConstIter
		{
			return ConstIter {
				.current = m_data,
				.limit = m_data + m_size,
			};
		}

		/// @brief Add a value to the end of the array list.
		/// @param value The value to add.
		constexpr auto push(T const &value) -> void { emplace(value); }
		/// @brief Add a value to the end of the array list.
		/// @param value The value to add.
		constexpr auto push(T &&value) -> void
		{
			emplace(static_cast<T &&>(value));
		}

		/// @brief Construct a value in place at the end of the array list.
		/// @tparam Args The types of the arguments to construct the value.
		/// @param args The arguments to construct the value.
		template<typename... Args> constexpr auto emplace(Args &&...args) -> T &
		{
			auto ensure_result { ensure_capacity(m_size + 1) };
			if (ensure_result.is_err())
				panic_error(ensure_result.unwrap_err());

			std::construct_at(&m_data[m_size], static_cast<Args &&>(args)...);
			return m_data[m_size++];
		}

		/// @brief Remove the last element from the array list.
		constexpr auto pop() -> void
		{
			if (m_size == 0)
				return;

			--m_size;
			m_data[m_size].~T();
		}

		/// @brief Remove all elements from the array list.
		constexpr auto clear() -> void
		{
			for (usize i = 0; i < m_size; ++i)
				m_data[i].~T();

			m_size = 0;
		}

		/// @brief Ensure that the array list has at least the specified
		/// capacity.
		constexpr auto reserve(usize capacity) -> Result<void, Errors>
		{
			return ensure_capacity(capacity);
		}

		/// @brief Remove the element at the specified index from the array
		/// list.
		/// @param index The index of the element to remove.
		auto remove_at(usize index) -> void
		{
			if (index >= m_size)
				return;

			m_data[index].~T();

			for (usize i = index; i + 1 < m_size; ++i) {
				new (&m_data[i]) T(static_cast<T &&>(m_data[i + 1]));
				m_data[i + 1].~T();
			}

			--m_size;
		}

		/// @brief Remove the first occurrence of the specified value from the
		/// array list.
		/// @param value The value to remove.
		/// @return An Option containing the index of the removed element if it
		/// was found, or an empty Option if it was not found.
		constexpr auto get(usize index) -> Option<T &>
		{
			if (index >= m_size)
				return { };

			return m_data[index];
		}

		/// @brief Get a reference to the element at the specified index in the
		/// array list.
		/// @param index The index of the element to get.
		/// @return An Option containing the index of the removed element if it
		/// was found, or an empty Option if it was not found.
		constexpr auto get(usize index) const -> Option<T const &>
		{
			if (index >= m_size)
				return { };

			return m_data[index];
		}

		/// @brief Get a reference to the last element in the array list.
		/// @return A reference to the last element in the array list.
		constexpr auto last() -> T & { return m_data[m_size - 1]; }
		/// @brief Get a reference to the last element in the array list.
		/// @return A reference to the last element in the array list.
		constexpr auto last() const -> T const & { return m_data[m_size - 1]; }

		/// @brief Get the number of elements in the array list.
		/// @return The number of elements in the array list.
		constexpr auto size() const -> usize { return m_size; }
		/// @brief Get the capacity of the array list.
		/// @return The capacity of the array list.
		constexpr auto capacity() const -> usize { return m_capacity; }
		/// @brief Check if the array list is empty.
		/// @return True if the array list is empty, false otherwise.
		constexpr auto is_empty() const -> bool { return m_size == 0; }

		/// @brief Get a pointer to the underlying array of elements in the
		/// array list.
		/// @return A pointer to the underlying array of elements in the array
		/// list.
		constexpr auto data() -> T * { return m_data; }
		/// @brief Get a pointer to the underlying array of elements in the
		/// array list.
		/// @return A pointer to the underlying array of elements in the array
		/// list.
		constexpr auto data() const -> T const * { return m_data; }

		/// @brief Get a span over the array list.
		/// @return A span over the array list.
		constexpr auto span() -> Span<T> { return Span<T>(data(), size()); }

		/// @brief Get a span over the array list.
		/// @return A span over the array list.
		constexpr auto span() const -> Span<T const>
		{
			return Span<T const>(data(), size());
		}

		/// @brief Get a span over the first elements of the array list.
		/// @param length The number of elements to include.
		/// @return A span over the requested prefix.
		constexpr auto span(usize length) -> Span<T> { return span(0, length); }

		/// @brief Get a span over the first elements of the array list.
		/// @param length The number of elements to include.
		/// @return A span over the requested prefix.
		constexpr auto span(usize length) const -> Span<T const>
		{
			return span(0, length);
		}

		/// @brief Get a span over a subrange of the array list.
		/// @param start The starting index of the span.
		/// @param length The number of elements to include.
		/// @return A span over the requested subrange.
		constexpr auto span(usize start, usize length) -> Span<T>
		{
			if (start >= size())
				return Span<T>(data(), 0);

			if (start + length > size())
				length = size() - start;

			return Span<T>(data() + start, length);
		}

		/// @brief Get a span over a subrange of the array list.
		/// @param start The starting index of the span.
		/// @param length The number of elements to include.
		/// @return A span over the requested subrange.
		constexpr auto span(usize start, usize length) const -> Span<T const>
		{
			if (start >= size())
				return Span<T const>(data(), 0);

			if (start + length > size())
				length = size() - start;

			return Span<T const>(data() + start, length);
		}

		constexpr auto operator[](usize index) -> T & { return m_data[index]; }
		constexpr auto operator[](usize index) const -> T const &
		{
			return m_data[index];
		}

	protected:
		static constexpr auto allocate(usize capacity) -> T *
		{
			if consteval {
				return std::allocator<T> { }.allocate(capacity);
			} else {
				return static_cast<T *>(
				    ::operator new(sizeof(T) * capacity, std::nothrow));
			}
		}

		static constexpr auto deallocate(T *data, usize capacity) -> void
		{
			if consteval {
				if (data)
					std::allocator<T> { }.deallocate(data, capacity);
			} else {
				::operator delete(data);
			}
		}

		constexpr auto ensure_capacity(usize wanted) -> Result<void, Errors>
		{
			if (wanted <= m_capacity)
				return Result<void, Errors>::Ok();

			usize new_capacity = m_capacity ? m_capacity * 2 : 8;

			if (new_capacity < wanted)
				new_capacity = wanted;

			T *new_data = allocate(new_capacity);
			if (new_data == nullptr)
				return Result<void, Errors>::Err(ErrorsV::OutOfMemory { });

			for (usize i = 0; i < m_size; ++i)
				std::construct_at(&new_data[i], static_cast<T &&>(m_data[i]));

			for (usize i = 0; i < m_size; ++i)
				m_data[i].~T();

			deallocate(m_data, m_capacity);

			m_data = new_data;
			m_capacity = new_capacity;

			return Result<void, Errors>::Ok();
		}

		T *m_data { nullptr };
		usize m_size { 0 };
		usize m_capacity { 0 };
	};

	}
}
