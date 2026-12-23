module;

#include <new>

export module CommonLib:Box;

import :Errors;
import :Platform;
import :Result;
import :TypeTraits;
import :Utility;

export {
	namespace CL {

	/// @brief A smart pointer that owns a heap-allocated object of type T.
	/// @tparam T The type of the object owned by the Box.
	template<typename T> struct Box {
		template<typename> friend struct Box;
		struct RawTag { };

		template<typename... Args>
		requires requires(Args &&...args) { T(forward<Args>(args)...); }
		explicit Box(Args &&...args)
		{
			auto result { make(forward<Args>(args)...) };
			if (result.is_err())
				panic_error(result.unwrap_err());

			*this = move(result.unwrap());
		}

		static auto make() -> Result<Box, Errors>
		{
			return Result<Box, Errors>::Ok(Box(RawTag { }));
		}

		template<typename... Args>
		static auto make(Args &&...args) -> Result<Box, Errors>
		{
			void *mem = ::operator new(sizeof(T), std::nothrow);
			if (mem == nullptr)
				return Result<Box, Errors>::Err(ErrorsV::OutOfMemory { });

			T *data = new (mem) T(forward<Args>(args)...);

			Box box(RawTag { });
			box.m_data = data;
			return Result<Box, Errors>::Ok(move(box));
		}

		~Box() { delete m_data; }

		Box(Box const &) = delete;
		Box &operator=(Box const &) = delete;

		Box(Box &&other) noexcept
		    : m_data { other.m_data }
		{
			other.m_data = nullptr;
		}

		template<typename U>
		requires(!SameAs<T, U> && IsConvertibleV<U *, T *>
		    && (SameAs<RemoveConstT<T>, RemoveConstT<U>>
		        || HasVirtualDestructorV<T>))
		Box(Box<U> &&other) noexcept
		    : m_data { other.m_data }
		{
			other.m_data = nullptr;
		}

		static auto adopt(T *ptr) -> Box
		{
			Box box(RawTag { });
			box.m_data = ptr;
			return box;
		}

		/// @brief Leak the owned object and return a pointer to it.
		/// @return A pointer to the owned object.
		T *leak()
		{
			T *ptr = m_data;
			m_data = nullptr;
			return ptr;
		}

		Box &operator=(Box &&other) noexcept
		{
			if (this != &other) {
				delete m_data;
				m_data = other.m_data;
				other.m_data = nullptr;
			}
			return *this;
		}

		template<typename U>
		requires(!SameAs<T, U> && IsConvertibleV<U *, T *>
		    && (SameAs<RemoveConstT<T>, RemoveConstT<U>>
		        || HasVirtualDestructorV<T>))
		Box &operator=(Box<U> &&other) noexcept
		{
			delete m_data;
			m_data = other.m_data;
			other.m_data = nullptr;
			return *this;
		}

		T &operator*() { return *m_data; }
		T const &operator*() const { return *m_data; }

		T *operator->() { return m_data; }
		T const *operator->() const { return m_data; }

		T *get() { return m_data; }
		T const *get() const { return m_data; }

	private:
		explicit Box(RawTag) { }

		T *m_data = nullptr;
	};

	}
}
