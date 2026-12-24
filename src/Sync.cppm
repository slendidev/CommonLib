export module CommonLib:Sync;

import :Atomic;
#if COMMONLIB_ENABLE_HOSTED
import :Platform;
import :Types;

extern "C" void commonlib_platform_futex_wait(
    u32 *address, u32 expected) noexcept;
extern "C" void commonlib_platform_futex_wake(u32 *address, bool all) noexcept;
#endif

export {
	namespace CL {

	class SpinLock {
	public:
		auto lock() noexcept -> void;
		auto unlock() noexcept -> void;

	private:
		Atomic<bool> m_locked { false };
	};

	class ScopedSpinLock {
	public:
		explicit ScopedSpinLock(SpinLock &lock) noexcept;
		ScopedSpinLock(ScopedSpinLock const &) = delete;
		auto operator=(ScopedSpinLock const &) -> ScopedSpinLock & = delete;
		~ScopedSpinLock();

	private:
		SpinLock &m_lock;
	};

#if COMMONLIB_ENABLE_HOSTED
	class Futex {
	public:
		explicit constexpr Futex(u32 value = 0) noexcept
		    : m_value { value }
		{
		}

		auto load() const noexcept -> u32;
		auto store(u32 value) noexcept -> void;
		auto exchange(u32 value) noexcept -> u32;
		auto compare_exchange(u32 &expected, u32 desired) noexcept -> bool;

		// Update the value before calling wake_one() or wake_all().
		auto wait(u32 expected) const noexcept -> void;
		auto wake_one() noexcept -> void;
		auto wake_all() noexcept -> void;

	private:
		friend class Mutex;
		alignas(4) Atomic<u32> m_value;
	};

	// Non-recursive.
	class Mutex {
	public:
		auto lock() noexcept -> void;
		auto try_lock() noexcept -> bool;
		auto unlock() noexcept -> void;

	private:
		Futex m_state;
	};

	class ScopedMutex {
	public:
		explicit ScopedMutex(Mutex &mutex) noexcept;
		ScopedMutex(ScopedMutex const &) = delete;
		auto operator=(ScopedMutex const &) -> ScopedMutex & = delete;
		~ScopedMutex();

	private:
		friend class ConditionVariable;
		Mutex &m_mutex;
	};

	class ConditionVariable {
	public:
		// Releases the mutex while waiting and reacquires it before returning.
		auto wait(ScopedMutex &guard) noexcept -> void;

		template<typename Predicate>
		auto wait(ScopedMutex &guard, Predicate predicate) noexcept(
		    noexcept(predicate())) -> void
		{
			while (!predicate())
				wait(guard);
		}

		auto notify_one() noexcept -> void;
		auto notify_all() noexcept -> void;

	private:
		struct Waiter {
			Futex ready;
			Waiter *next { nullptr };
		};

		auto wake_first() noexcept -> void;

		Mutex m_mutex;
		Waiter *m_first { nullptr };
		Waiter *m_last { nullptr };
	};

	class Semaphore {
	public:
		using Count = decltype(static_cast<char *>(nullptr)
		    - static_cast<char *>(nullptr));

		explicit Semaphore(Count count = 0) noexcept;

		static constexpr auto max() noexcept -> Count { return 0x7fffffff; }

		auto acquire() noexcept -> void;
		auto try_acquire() noexcept -> bool;
		auto release(Count count = 1) noexcept -> void;

	private:
		Futex m_permits;
	};

	// Non-recursive. Waiting writers take precedence over new readers.
	class ReadWriteLock {
	public:
		auto lock() noexcept -> void;
		auto try_lock() noexcept -> bool;
		auto unlock() noexcept -> void;
		auto lock_shared() noexcept -> void;
		auto try_lock_shared() noexcept -> bool;
		auto unlock_shared() noexcept -> void;

	private:
		Mutex m_mutex;
		ConditionVariable m_readers;
		ConditionVariable m_writers;
		usize m_reader_count { 0 };
		usize m_waiting_writers { 0 };
		bool m_writing { false };
	};

	class ScopedReadLock {
	public:
		explicit ScopedReadLock(ReadWriteLock &lock) noexcept;
		ScopedReadLock(ScopedReadLock const &) = delete;
		auto operator=(ScopedReadLock const &) -> ScopedReadLock & = delete;
		~ScopedReadLock();

	private:
		ReadWriteLock &m_lock;
	};

	class ScopedWriteLock {
	public:
		explicit ScopedWriteLock(ReadWriteLock &lock) noexcept;
		ScopedWriteLock(ScopedWriteLock const &) = delete;
		auto operator=(ScopedWriteLock const &) -> ScopedWriteLock & = delete;
		~ScopedWriteLock();

	private:
		ReadWriteLock &m_lock;
	};

	class Barrier {
	public:
		explicit Barrier(usize participants) noexcept;

		// Each participant arrives once per phase. The last arrival returns
		// true.
		auto arrive_and_wait() noexcept -> bool;

	private:
		Mutex m_mutex;
		ConditionVariable m_advanced;
		usize const m_participants;
		usize m_remaining;
		usize m_phase { 0 };
	};
#endif

	}
}

namespace CL {

auto SpinLock::lock() noexcept -> void
{
	while (m_locked.exchange(true, MemoryOrder::Acquire)) { }
}

auto SpinLock::unlock() noexcept -> void
{
	m_locked.store(false, MemoryOrder::Release);
}

ScopedSpinLock::ScopedSpinLock(SpinLock &lock) noexcept
    : m_lock { lock }
{
	m_lock.lock();
}

ScopedSpinLock::~ScopedSpinLock() { m_lock.unlock(); }

#if COMMONLIB_ENABLE_HOSTED
auto Futex::load() const noexcept -> u32 { return m_value.load(); }

auto Futex::store(u32 value) noexcept -> void { m_value.store(value); }

auto Futex::exchange(u32 value) noexcept -> u32
{
	return m_value.exchange(value);
}

auto Futex::compare_exchange(u32 &expected, u32 desired) noexcept -> bool
{
	return m_value.compare_exchange(expected, desired);
}

auto Futex::wait(u32 expected) const noexcept -> void
{
	while (load() == expected)
		commonlib_platform_futex_wait(&m_value.m_value, expected);
}

auto Futex::wake_one() noexcept -> void
{
	commonlib_platform_futex_wake(&m_value.m_value, false);
}

auto Futex::wake_all() noexcept -> void
{
	commonlib_platform_futex_wake(&m_value.m_value, true);
}

auto Mutex::lock() noexcept -> void
{
	if (try_lock())
		return;

	// 0 is unlocked, 1 is locked, and 2 means there may be waiters.
	while (m_state.m_value.exchange(2, MemoryOrder::Acquire) != 0)
		m_state.wait(2);
}

auto Mutex::try_lock() noexcept -> bool
{
	u32 unlocked { 0 };
	return m_state.m_value.compare_exchange(
	    unlocked, 1, MemoryOrder::Acquire, MemoryOrder::Relaxed);
}

auto Mutex::unlock() noexcept -> void
{
	if (m_state.m_value.exchange(0, MemoryOrder::Release) == 2)
		m_state.wake_one();
}

ScopedMutex::ScopedMutex(Mutex &mutex) noexcept
    : m_mutex { mutex }
{
	m_mutex.lock();
}

ScopedMutex::~ScopedMutex() { m_mutex.unlock(); }

auto ConditionVariable::wait(ScopedMutex &guard) noexcept -> void
{
	Waiter waiter;
	{
		ScopedMutex lock { m_mutex };
		if (m_last != nullptr)
			m_last->next = &waiter;
		else
			m_first = &waiter;
		m_last = &waiter;
	}

	guard.m_mutex.unlock();
	waiter.ready.wait(0);
	{
		// Keep the stack waiter alive until the notifier finishes waking it.
		ScopedMutex lock { m_mutex };
	}
	guard.m_mutex.lock();
}

auto ConditionVariable::wake_first() noexcept -> void
{
	auto *waiter { m_first };
	m_first = waiter->next;
	if (m_first == nullptr)
		m_last = nullptr;

	waiter->ready.store(1);
	waiter->ready.wake_one();
}

auto ConditionVariable::notify_one() noexcept -> void
{
	ScopedMutex lock { m_mutex };
	if (m_first != nullptr)
		wake_first();
}

auto ConditionVariable::notify_all() noexcept -> void
{
	ScopedMutex lock { m_mutex };
	while (m_first != nullptr)
		wake_first();
}

Semaphore::Semaphore(Count count) noexcept
{
	if (count < 0 || count > max())
		panic("Invalid semaphore count");
	m_permits.store(static_cast<u32>(count));
}

auto Semaphore::acquire() noexcept -> void
{
	while (!try_acquire())
		m_permits.wait(0);
}

auto Semaphore::try_acquire() noexcept -> bool
{
	auto available { m_permits.load() };
	while (available != 0) {
		if (m_permits.compare_exchange(available, available - 1))
			return true;
	}
	return false;
}

auto Semaphore::release(Count count) noexcept -> void
{
	if (count == 0)
		return;
	if (count < 0 || count > max())
		panic("Invalid semaphore release count");

	auto increment { static_cast<u32>(count) };
	auto available { m_permits.load() };
	do {
		if (available > static_cast<u32>(max()) - increment)
			panic("Semaphore count overflow");
	} while (!m_permits.compare_exchange(available, available + increment));

	if (increment == 1)
		m_permits.wake_one();
	else
		m_permits.wake_all();
}

auto ReadWriteLock::lock() noexcept -> void
{
	ScopedMutex guard { m_mutex };
	++m_waiting_writers;
	m_writers.wait(
	    guard, [&] noexcept { return !m_writing && m_reader_count == 0; });
	--m_waiting_writers;
	m_writing = true;
}

auto ReadWriteLock::try_lock() noexcept -> bool
{
	if (!m_mutex.try_lock())
		return false;

	auto acquired { !m_writing && m_reader_count == 0
		&& m_waiting_writers == 0 };
	if (acquired)
		m_writing = true;
	m_mutex.unlock();
	return acquired;
}

auto ReadWriteLock::unlock() noexcept -> void
{
	ScopedMutex guard { m_mutex };
	m_writing = false;
	if (m_waiting_writers != 0)
		m_writers.notify_one();
	else
		m_readers.notify_all();
}

auto ReadWriteLock::lock_shared() noexcept -> void
{
	ScopedMutex guard { m_mutex };
	m_readers.wait(
	    guard, [&] noexcept { return !m_writing && m_waiting_writers == 0; });
	++m_reader_count;
}

auto ReadWriteLock::try_lock_shared() noexcept -> bool
{
	if (!m_mutex.try_lock())
		return false;

	auto acquired { !m_writing && m_waiting_writers == 0 };
	if (acquired)
		++m_reader_count;
	m_mutex.unlock();
	return acquired;
}

auto ReadWriteLock::unlock_shared() noexcept -> void
{
	ScopedMutex guard { m_mutex };
	--m_reader_count;
	if (m_reader_count == 0 && m_waiting_writers != 0)
		m_writers.notify_one();
}

ScopedReadLock::ScopedReadLock(ReadWriteLock &lock) noexcept
    : m_lock { lock }
{
	m_lock.lock_shared();
}

ScopedReadLock::~ScopedReadLock() { m_lock.unlock_shared(); }

ScopedWriteLock::ScopedWriteLock(ReadWriteLock &lock) noexcept
    : m_lock { lock }
{
	m_lock.lock();
}

ScopedWriteLock::~ScopedWriteLock() { m_lock.unlock(); }

Barrier::Barrier(usize participants) noexcept
    : m_participants { participants }
    , m_remaining { participants }
{
	if (participants == 0)
		panic("Barrier requires at least one participant");
}

auto Barrier::arrive_and_wait() noexcept -> bool
{
	ScopedMutex guard { m_mutex };
	auto phase { m_phase };
	if (--m_remaining == 0) {
		m_remaining = m_participants;
		++m_phase;
		m_advanced.notify_all();
		return true;
	}

	m_advanced.wait(guard, [&] noexcept { return m_phase != phase; });
	return false;
}
#endif

}
