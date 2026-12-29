export module CommonLib:Iterator;

import :Option;
import :Pair;
import :TypeList;
import :Types;
import :TypeTraits;
import :UtilityBase;

export {
	namespace CL {

	template<class T>
	concept DoubleEndedIterator = requires(T t) {
		t.next();
		t.next_back();
	};

	template<class Iter> struct IteratorRangeCursor {
		using Item = decltype(declval<Iter &>().next());

		Iter *iter;
		Item item;

		explicit IteratorRangeCursor(Iter &iter)
		    : iter { &iter }
		    , item { iter.next() }
		{
		}

		auto operator*() -> decltype(*item) { return *item; }

		auto operator++() -> IteratorRangeCursor &
		{
			auto next = iter->next();
			if constexpr (requires { item.emplace(move(*next)); }) {
				if (next)
					item.emplace(move(*next));
				else
					item.reset();
			} else {
				item = move(next);
			}
			return *this;
		}

		template<class Sentinel> auto operator!=(Sentinel const &) const -> bool
		{
			return static_cast<bool>(item);
		}
	};

	struct IteratorRangeSentinel { };

	template<class Iter, class F> struct MapIter;
	template<class Iter, class P> struct FilterIter;
	template<class Iter> struct EnumerateIter;
	template<class Iter> struct TakeIter;
	template<class Iter> struct SkipIter;
	template<class Iter, usize N> struct ArrayChunksIter;
	template<DoubleEndedIterator Iter> struct ReverseIter;
	template<class Iter> struct BorrowIter;

	template<typename T, usize N> struct Array;

	namespace detail {
	template<class Next, usize N> struct ChunkRemainder;
	}

	/// @brief A base class for iterators that provides common iterator methods
	/// such as map, filter, collect, etc.
	/// @tparam Self The type of the derived iterator class.
	template<class Self> struct Iterator {
		constexpr Self &self() { return static_cast<Self &>(*this); }

		auto begin() { return IteratorRangeCursor<Self> { self() }; }
		auto end() const { return IteratorRangeSentinel { }; }

		template<class F> auto map(F f) & = delete;
		/// @brief Create a new iterator that applies a function to each element
		/// of the original iterator.
		/// @tparam F The type of the function to apply to each element of the
		/// original iterator.
		/// @param f The function to apply to each element of the original
		/// iterator.
		/// @return A new iterator that applies the function to each element of
		/// the original iterator.
		///
		/// @code
		/// auto doubled { range(3).map([](auto x) { return x * 2; }) };
		/// @endcode
		template<class F> auto map(F f) &&
		{
			return MapIter<Self, F>(move(self()), move(f));
		}
		template<class P> auto filter(P pred) & = delete;
		/// @brief Create a new iterator that filters the elements of the
		/// original iterator using a predicate function.
		/// @tparam P The type of the predicate function to use for filtering
		/// the elements of the original iterator.
		/// @param pred The predicate function to use for filtering the elements
		/// of the original iterator.
		/// @return A new iterator that filters the elements of the original
		/// iterator using the specified predicate function.
		///
		/// @code
		/// auto evens { range(6).filter([](auto x) { return x % 2 == 0; }) };
		/// @endcode
		template<class P> auto filter(P pred) &&
		{
			return FilterIter<Self, P>(move(self()), move(pred));
		}
		auto enumerate() & = delete;
		/// @brief Create a new iterator that yields `(index, value)` pairs.
		/// @return A new iterator that yields the zero-based index with each
		/// element from the original iterator.
		///
		/// @code
		/// auto indexed { range(3).enumerate() };
		/// @endcode
		auto enumerate() && { return EnumerateIter<Self>(move(self())); }
		auto take(usize count) & = delete;
		/// @brief Lazily yield at most the first count remaining elements.
		/// @param count The maximum number of elements to yield.
		/// @return An iterator over the selected elements.
		/// @code
		/// auto first_three { range(5).take(3) };
		/// @endcode
		auto take(usize count) &&
		{
			return TakeIter<Self>(move(self()), count);
		}
		auto skip(usize count) & = delete;
		/// @brief Lazily skip the first count remaining elements.
		/// @param count The number of elements to skip.
		/// @return An iterator over the elements after those skipped.
		/// @code
		/// auto after_two { range(5).skip(2) };
		/// @endcode
		auto skip(usize count) &&
		{
			return SkipIter<Self>(move(self()), count);
		}
		auto take_one() & = delete;
		/// @brief Consume the iterator and return its next element.
		/// @return An Option containing the next element, or none if exhausted.
		/// @code
		/// auto first { range(5).take_one() };
		/// @endcode
		auto take_one() && { return self().next(); }

		/// @brief Read the next N items into a fixed-size array.
		/// If the iterator ends early, Err contains an iterator over the
		/// items already read. Reference items retain their referents.
		template<usize N> constexpr auto next_chunk()
		{
			using Remainder
			    = detail::ChunkRemainder<decltype(self().next()), N>;
			using Chunk = Result<typename Remainder::Array, Remainder>;
			Remainder items;
			for (usize i = 0; i < N; ++i) {
				auto item = self().next();
				if (!item)
					return Chunk::Err(move(items));
				items.push(item);
			}
			return Chunk::Ok(items.into_array(MakeIndexSequence<N> { }));
		}

		template<usize N> auto array_chunks() & = delete;
		/// @brief Lazily yield successive arrays of N items in iteration order.
		/// N must be positive. Use into_remainder() after exhaustion
		/// to read any trailing items.
		template<usize N>
		requires(N > 0) constexpr auto array_chunks() &&
		{
			return ArrayChunksIter<Self, N>(move(self()));
		}

		template<class F> void for_each(F f) & = delete;
		/// @brief Apply a function to each element of the iterator.
		/// @tparam F The type of the function to apply to each element of the
		/// iterator.
		/// @param f The function to apply to each element of the iterator.
		///
		/// @code
		/// range(3).for_each([](auto x) {
		///     // use x
		/// });
		/// @endcode
		template<class F> void for_each(F f) &&
		{
			while (auto x { self().next() })
				f(*x);
		}

		template<class Container> auto collect() & -> Container = delete;
		/// @brief Collect the elements of the iterator into a container.
		/// @tparam Container The type of the container to collect the elements
		/// into. The container must have a push method that can be used to add
		/// elements to the container.
		/// @param container The container to collect the elements into.
		/// @return The container with the collected elements.
		///
		/// @code
		/// auto values { range(3).collect<ArrayList>() };
		/// @endcode
		template<template<class...> class Container> auto collect() &&
		{
			using Item = RemoveConstRef<decltype(*declval<Self>().next())>;
			Container<Item> result;

			while (auto x { self().next() })
				result.push(*x);

			return result;
		}

		/// @brief Collect the first N items into an Array with an inferred
		/// element type. On early exhaustion, Err contains the partial items.
		/// @code
		/// auto values = range(3).collect<Array, 3>().unwrap();
		/// @endcode
		template<template<class, usize> class Container, usize N>
		requires IsSameV<Container<int, N>, Array<int, N>>
		constexpr auto collect() &&
		{
			return self().template next_chunk<N>();
		}

		template<template<class...> class Container, class P>
		auto partition(P pred) & = delete;
		/// @brief Collect elements into matching and non-matching containers.
		/// @tparam Container A container template with a push method.
		/// @tparam P The predicate type.
		/// @param pred The predicate used to divide the elements.
		/// @return A pair containing matching elements first and the rest
		/// second, preserving their original order within each container.
		/// @code
		/// auto parts { range(5).partition<ArrayList>([](int x) { return x % 2
		/// == 0; }) };
		/// @endcode
		template<template<class...> class Container, class P>
		auto partition(P pred) &&
		{
			using Item = RemoveConstRef<decltype(*declval<Self>().next())>;
			Pair<Container<Item>, Container<Item>> result;

			while (auto x { self().next() }) {
				if (pred(*x))
					result.first.push(*x);
				else
					result.second.push(*x);
			}

			return result;
		}

		auto rev() & = delete;
		/// @brief Create a new iterator that iterates over the elements of the
		/// original iterator in reverse order.
		/// @return A new iterator that iterates over the elements of the
		/// original iterator in reverse order.
		///
		/// @code
		/// auto reversed { range(3).rev() };
		/// @endcode
		auto rev() &&
		requires DoubleEndedIterator<Self>
		{
			return ReverseIter<Self>(move(self()));
		}

		template<class Other> auto eq(Other other) & -> bool = delete;
		/// @brief Check if the elements of the iterator are equal to the
		/// elements of another iterator.
		/// @tparam Other The type of the other iterator to compare with. The
		/// other iterator must produce elements of the same type as the
		/// original iterator.
		/// @param other The other iterator to compare with.
		/// @return True if the elements of the original iterator are equal to
		/// the elements of the other iterator, false otherwise.
		///
		/// @code
		/// bool same { range(3).eq(range(3)) };
		/// @endcode
		template<class Other> auto eq(Other other) && -> bool
		{
			while (true) {
				auto a { self().next() };
				auto b { other.next() };

				if (!a && !b)
					return true;

				if (!a || !b)
					return false;

				if (*a != *b)
					return false;
			}
		}

		template<class P> auto any(P pred) & -> bool = delete;
		/// @brief Check if any element of the iterator satisfies a predicate
		/// function.
		/// @tparam P The type of the predicate function to use for checking the
		/// elements of the iterator.
		/// @param pred The predicate function to use for checking the elements
		/// of the iterator.
		/// @return True if any element of the iterator satisfies the predicate
		/// function, false otherwise.
		///
		/// @code
		/// bool has_even { range(3).any([](auto x) { return x % 2 == 0; }) };
		/// @endcode
		template<class P> auto any(P pred) && -> bool
		{
			return move(self()).find_if(move(pred)).is_some();
		}

		template<class P> auto every(P pred) & -> bool = delete;
		/// @brief Check if every element of the iterator satisfies a predicate
		/// function.
		/// @tparam P The type of the predicate function to use for checking the
		/// elements of the iterator.
		/// @param pred The predicate function to use for checking the elements
		/// of the iterator.
		/// @return True if every element of the iterator satisfies the
		/// predicate function, false otherwise.
		///
		/// @code
		/// bool all_even { range(3).every([](auto x) { return x % 2 == 0; }) };
		/// @endcode
		template<class P> auto every(P pred) && -> bool
		{
			while (auto x { self().next() }) {
				if (!pred(*x))
					return false;
			}
			return true;
		}

		template<class P> auto find_if(P pred) & = delete;
		/// @brief Find the first element of the iterator that satisfies a
		/// predicate function.
		/// @tparam P The type of the predicate function to use for finding the
		/// element of the iterator.
		/// @param pred The predicate function to use for finding the element of
		/// the iterator.
		/// @return An Option containing the first element of the iterator that
		/// satisfies the predicate function if such an element exists, or an
		/// empty Option if no such element exists.
		///
		/// @code
		/// auto first_even { range(5).find_if([](auto x) { return x % 2 == 0;
		/// }) };
		/// @endcode
		template<class P> auto find_if(P pred) &&
		{
			while (auto x { self().next() }) {
				if (pred(*x))
					return x;
			}
			return decltype(self().next()) { };
		}

		template<class Value> auto find(Value const &value) & = delete;
		/// @brief Find the first element of the iterator that is equal to a
		/// specified value.
		/// @tparam Value The type of the value to find in the iterator. The
		/// value must be comparable with the elements of the iterator using the
		/// equality operator.
		/// @param value The value to find in the iterator.
		/// @return An Option containing the first element of the iterator that
		/// is equal to the specified value if such an element exists, or an
		/// empty Option if no such element exists.
		///
		/// @code
		/// auto found { range(5).find(3) };
		/// @endcode
		template<class Value> auto find(Value const &value) &&
		{
			return move(self()).find_if(
			    [&](auto const &x) { return x == value; });
		}
	};

	namespace detail {

	template<class T, usize N>
	struct ChunkRemainder<Option<T>, N>
	    : Iterator<ChunkRemainder<Option<T>, N>> {
		using Array = CL::Array<T, N>;

		constexpr auto size() const -> usize { return m_back - m_front; }

		constexpr auto next() -> Option<T>
		{
			if (m_front == m_back)
				return { };
			return take(m_front++);
		}

		constexpr auto next_back() -> Option<T>
		{
			if (m_front == m_back)
				return { };
			return take(--m_back);
		}

	private:
		template<class> friend struct CL::Iterator;

		constexpr auto push(Option<T> &item) -> void
		{
			auto &slot = m_items[m_back];
			if constexpr (IsReferenceV<T>)
				slot = item;
			else
				slot.emplace(move(item.get_unsafe()));
			++m_back;
		}

		template<usize... I>
		constexpr auto into_array(IndexSequence<I...>) -> Array
		{
			return Array::from_elements(
			    static_cast<T &&>(m_items[I].get_unsafe())...);
		}

		constexpr auto take(usize index) -> Option<T>
		{
			auto result = move(m_items[index]);
			m_items[index].reset();
			return result;
		}

		CL::Array<Option<T>, N> m_items { };
		usize m_front { };
		usize m_back { };
	};

	} // namespace detail

	template<class Iter, class F> struct MapIter : Iterator<MapIter<Iter, F>> {
		Iter iter;
		F f;

		MapIter(Iter iter, F f)
		    : iter { move(iter) }
		    , f { move(f) }
		{
		}

		auto next()
		{
			return next_impl([](Iter &iter) { return iter.next(); });
		}

		auto next_back()
		requires DoubleEndedIterator<Iter>
		{
			return next_impl([](Iter &iter) { return iter.next_back(); });
		}

	private:
		template<class Next> auto next_impl(Next next)
		{
			auto x { next(iter) };

			using Out = InvokeResultT<F, decltype(*x)>;

			if (!x)
				return Option<Out> { };

			return Option<Out> { f(*x) };
		}
	};

	template<class Iter, class P>
	struct FilterIter : Iterator<FilterIter<Iter, P>> {
		Iter iter;
		P pred;

		FilterIter(Iter iter, P pred)
		    : iter { move(iter) }
		    , pred { move(pred) }
		{
		}

		auto next()
		{
			return next_impl([](Iter &iter) { return iter.next(); });
		}

		auto next_back()
		requires DoubleEndedIterator<Iter>
		{
			return next_impl([](Iter &iter) { return iter.next_back(); });
		}

	private:
		template<class Next> auto next_impl(Next next)
		{
			while (auto x { next(iter) }) {
				if (pred(*x))
					return x;
			}

			return decltype(next(iter)) { };
		}
	};

	template<class Iter> struct TakeIter : Iterator<TakeIter<Iter>> {
		Iter iter;
		usize remaining;

		TakeIter(Iter iter, usize count)
		    : iter { move(iter) }
		    , remaining { count }
		{
		}

		auto next()
		{
			if (remaining == 0)
				return decltype(iter.next()) { };

			--remaining;
			return iter.next();
		}
	};

	template<class Iter> struct SkipIter : Iterator<SkipIter<Iter>> {
		Iter iter;
		usize remaining;

		SkipIter(Iter iter, usize count)
		    : iter { move(iter) }
		    , remaining { count }
		{
		}

		auto next()
		{
			while (remaining != 0) {
				--remaining;
				if (!iter.next()) {
					remaining = 0;
					return decltype(iter.next()) { };
				}
			}
			return iter.next();
		}
	};

	template<class Iter, usize N>
	struct ArrayChunksIter : Iterator<ArrayChunksIter<Iter, N>> {
		using Remainder
		    = detail::ChunkRemainder<decltype(declval<Iter &>().next()), N>;

		constexpr explicit ArrayChunksIter(Iter iter)
		    : m_iter { move(iter) }
		{
		}

		constexpr auto next()
		{
			using Chunk = decltype(m_iter.template next_chunk<N>().ok());
			if (m_remainder)
				return Chunk { };

			auto chunk = m_iter.template next_chunk<N>();
			if (chunk.is_err())
				m_remainder.emplace(move(chunk).unwrap_err());
			return move(chunk).ok();
		}

		/// @brief Consume the adapter and return its trailing items.
		/// Returns none until next() has reported exhaustion.
		constexpr auto into_remainder() && -> Option<Remainder>
		{
			return move(m_remainder);
		}

	private:
		static_assert(N > 0);
		Iter m_iter;
		Option<Remainder> m_remainder;
	};

	template<class Iter> struct EnumerateIter : Iterator<EnumerateIter<Iter>> {
		Iter iter;
		usize index { };

		EnumerateIter(Iter iter)
		    : iter { move(iter) }
		{
		}

		auto next()
		{
			auto x { iter.next() };

			if (!x)
				return Option<Pair<usize, RemoveReferenceT<decltype(*x)>>> { };

			auto value { *x };
			return Option<Pair<usize, RemoveReferenceT<decltype(*x)>>> {
				Pair<usize, RemoveReferenceT<decltype(*x)>> { index++, value },
			};
		}
	};

	template<DoubleEndedIterator Iter>
	struct ReverseIter : Iterator<ReverseIter<Iter>> {
		Iter iter;

		ReverseIter(Iter iter)
		    : iter { move(iter) }
		{
		}

		auto next() { return iter.next_back(); }

		auto next_back() { return iter.next(); }
	};

	template<class Iter> struct BorrowIter : Iterator<BorrowIter<Iter>> {
		Iter front;
		Iter back;

		BorrowIter(Iter front, Iter back)
		    : front { move(front) }
		    , back { move(back) }
		{
		}

		auto iter() { return move(*this); }

		auto next()
		{
			using Ref = decltype(*declval<Iter &>());

			if (front == back)
				return Option<Ref> { };

			auto &&value { *front };
			++front;
			return Option<Ref> { value };
		}

		auto next_back()
		requires requires(Iter &iter) { --iter; }
		{
			using Ref = decltype(*declval<Iter &>());

			if (front == back)
				return Option<Ref> { };

			--back;
			auto &&value { *back };
			return Option<Ref> { value };
		}
	};

	template<class Iter> auto borrow_iter(Iter begin, Iter end)
	{
		return BorrowIter<Iter> { move(begin), move(end) };
	}

	template<class Container>
	requires requires(Container &container) {
		container.begin();
		container.end();
	} auto borrow_iter(Container &container)
	{
		return borrow_iter(container.begin(), container.end());
	}

	template<class Container>
	requires requires(Container const &container) {
		container.begin();
		container.end();
	} auto borrow_iter(Container const &container)
	{
		return borrow_iter(container.begin(), container.end());
	}

	template<class T>
	concept Iterable = requires(T t) { t.iter().next(); };

	}
}
