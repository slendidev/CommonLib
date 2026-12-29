module;

#include <tuple>

export module CommonLib:Array;

import :InitializerList;
import :Iterator;
import :Option;
import :Types;

export {
	namespace CL {

	namespace detail {

	struct ArrayElements { };

	template<typename T, usize N> struct ArrayStorage {
		constexpr ArrayStorage() = default;

		template<typename... Values>
		constexpr ArrayStorage(ArrayElements, Values &&...values)
		    : elements { static_cast<Values &&>(values)... }
		{
		}

		constexpr auto data() -> T * { return elements; }
		constexpr auto data() const -> T const * { return elements; }

	private:
		T elements[N];
	};

	template<typename T> struct ArrayStorage<T, 0> {
		constexpr ArrayStorage() = default;
		constexpr explicit ArrayStorage(ArrayElements) { }

		constexpr auto data() -> T * { return nullptr; }
		constexpr auto data() const -> T const * { return nullptr; }
	};

	}

	/// @brief A fixed-size array of elements of type T.
	/// @tparam T The type of the elements in the array.
	/// @tparam N The size of the array.
	template<typename T, usize N> struct Array {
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

		constexpr Array() = default;

		template<usize M>
		requires(M == N) constexpr Array(T const (&data)[M])
		{
			for (usize i = 0; i < N; i++)
				m_storage.data()[i] = data[i];
		}

		constexpr Array(InitializerList<T> init)
		{
			usize i = 0;
			for (auto const &value : init) {
				if (i >= N)
					break;
				m_storage.data()[i++] = value;
			}
		}

		auto iter() -> Iter
		{
			return Iter {
				.current = m_storage.data(),
				.limit = m_storage.data() + N,
			};
		}
		auto iter() const -> ConstIter
		{
			return ConstIter {
				.current = m_storage.data(),
				.limit = m_storage.data() + N,
			};
		}

		constexpr auto get(usize index) -> Option<T &>
		{
			if (index >= N)
				return { };
			return m_storage.data()[index];
		}

		constexpr auto get(usize index) const -> Option<T const &>
		{
			if (index >= N)
				return { };
			return m_storage.data()[index];
		}

		constexpr auto last() -> T & { return m_storage.data()[N - 1]; }
		constexpr auto last() const -> T const &
		{
			return m_storage.data()[N - 1];
		}

		constexpr auto size() const -> usize { return N; }

		constexpr auto data() -> T * { return m_storage.data(); }
		constexpr auto data() const -> T const * { return m_storage.data(); }

		constexpr auto operator[](usize index) -> T &
		{
			return m_storage.data()[index];
		}
		constexpr auto operator[](usize index) const -> T const &
		{
			return m_storage.data()[index];
		}

	private:
		template<class, usize> friend struct detail::ChunkRemainder;
		template<typename, usize> friend struct Array;

		template<typename... Values>
		static constexpr auto from_elements(Values &&...values) -> Array
		{
			static_assert(sizeof...(Values) == N);
			return Array(
			    detail::ArrayElements { }, static_cast<Values &&>(values)...);
		}

		template<typename... Values>
		constexpr Array(detail::ArrayElements tag, Values &&...values)
		    : m_storage(tag, static_cast<Values &&>(values)...)
		{
		}

		detail::ArrayStorage<T, N> m_storage;
	};

	/// @brief A fixed-size array of references to existing elements.
	template<typename T, usize N> struct Array<T &, N> {
		constexpr Array()
		requires(N == 0) = default;

		auto iter() const
		{
			return m_items.iter().map([](T *item) -> T & { return *item; });
		}

		constexpr auto get(usize index) const -> Option<T &>
		{
			if (index >= N)
				return { };
			return *m_items[index];
		}

		constexpr auto last() const -> T & { return *m_items.last(); }
		constexpr auto size() const -> usize { return N; }
		constexpr auto operator[](usize index) const -> T &
		{
			return *m_items[index];
		}

	private:
		template<class, usize> friend struct detail::ChunkRemainder;

		template<typename... Values>
		static constexpr auto from_elements(Values &...values) -> Array
		{
			return Array(Array<T *, N>::from_elements(&values...));
		}

		constexpr explicit Array(Array<T *, N> items)
		    : m_items(items)
		{
		}

		Array<T *, N> m_items;
	};

	template<usize I, typename T, usize N>
	constexpr auto get(Array<T, N> &array) -> T &
	{
		static_assert(I < N);
		return array[I];
	}

	template<usize I, typename T, usize N>
	constexpr auto get(Array<T, N> const &array) -> T const &
	{
		static_assert(I < N);
		return array[I];
	}

	template<usize I, typename T, usize N>
	constexpr auto get(Array<T, N> &&array) -> T &&
	{
		return static_cast<T &&>(get<I>(array));
	}

	template<usize I, typename T, usize N>
	constexpr auto get(Array<T, N> const &&array) -> T const &&
	{
		return static_cast<T const &&>(get<I>(array));
	}

	}
}

export namespace std {

// Make the primary traits visible to consumers that only import CommonLib.
using std::tuple_element;
using std::tuple_size;

template<typename T, size_t N>
struct tuple_size<CL::Array<T, N>> : integral_constant<size_t, N> { };

template<size_t I, typename T, size_t N>
struct tuple_element<I, CL::Array<T, N>> {
	static_assert(I < N);
	using type = T;
};

}
