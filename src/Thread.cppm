export module CommonLib:Thread;

import :Platform;
import :Sync;
import :Types;
import :UtilityBase;

extern "C" void *commonlib_platform_thread_start(
    void *(*entry)(void *) noexcept, void *context) noexcept;
extern "C" bool commonlib_platform_thread_join(void *handle) noexcept;
extern "C" bool commonlib_platform_thread_detach(void *handle) noexcept;

namespace CL::detail {

struct ThreadTask {
	void (*invoke)(ThreadTask *) noexcept;
	void (*destroy)(ThreadTask *) noexcept;
	ThreadTask *next { nullptr };

	auto run() noexcept -> void
	{
		invoke(this);
		destroy(this);
	}

	static auto entry(void *context) noexcept -> void *
	{
		static_cast<ThreadTask *>(context)->run();
		return nullptr;
	}
};

template<typename F> struct CallableThreadTask : ThreadTask {
	explicit CallableThreadTask(F &&callable)
	    : ThreadTask {
		    [](ThreadTask *task) noexcept {
		        (void)static_cast<CallableThreadTask *>(task)->function();
		    },
		    [](ThreadTask *task) noexcept {
		        delete static_cast<CallableThreadTask *>(task);
		    },
	    }
	    , function { CL::move(callable) }
	{
	}

	F function;
};

}

export namespace CL {

class Thread {
public:
	Thread() = default;
	Thread(Thread const &) = delete;
	auto operator=(Thread const &) -> Thread & = delete;
	Thread(Thread &&other) noexcept;
	auto operator=(Thread &&other) noexcept -> Thread &;

	// Destruction and move assignment join any thread still owned here.
	~Thread();

	// An exception escaping the callable terminates the process.
	template<typename F>
	requires requires(F &function) { function(); }
	[[nodiscard]] static auto spawn(F function) -> Thread
	{
		auto *task { new detail::CallableThreadTask<F> { CL::move(function) } };
		auto *handle { commonlib_platform_thread_start(
			detail::ThreadTask::entry, task) };
		if (handle == nullptr) {
			task->destroy(task);
			panic("Could not start thread");
		}
		return Thread { handle };
	}

	[[nodiscard]] auto joinable() const noexcept -> bool;
	auto join() noexcept -> void;
	auto detach() noexcept -> void;

private:
	friend class ThreadPool;

	explicit Thread(void *handle) noexcept
	    : m_handle { handle }
	{
	}

	void *m_handle { nullptr };
};

class ThreadPool {
public:
	explicit ThreadPool(usize workers);
	ThreadPool(ThreadPool const &) = delete;
	auto operator=(ThreadPool const &) -> ThreadPool & = delete;
	~ThreadPool();

	// Returns false once shutdown begins.
	template<typename F>
	requires requires(F &function) { function(); }
	auto submit(F function) -> bool
	{
		auto *task { new detail::CallableThreadTask<F> { CL::move(function) } };
		if (enqueue(task))
			return true;

		task->destroy(task);
		return false;
	}

	// Waits for the queue to empty and all active jobs to finish.
	auto wait_idle() noexcept -> void;
	// Rejects new jobs, drains accepted jobs, and joins workers.
	auto shutdown() noexcept -> void;

private:
	auto enqueue(detail::ThreadTask *task) noexcept -> bool;
	static auto worker_entry(void *context) noexcept -> void *;
	auto work() noexcept -> void;

	Mutex m_mutex;
	ConditionVariable m_work_ready;
	ConditionVariable m_idle;
	Mutex m_shutdown_mutex;
	Thread *m_workers { nullptr };
	usize m_worker_count { 0 };
	detail::ThreadTask *m_first { nullptr };
	detail::ThreadTask *m_last { nullptr };
	usize m_active { 0 };
	bool m_accepting { true };
};

}

namespace CL {

Thread::Thread(Thread &&other) noexcept
    : m_handle { other.m_handle }
{
	other.m_handle = nullptr;
}

auto Thread::operator=(Thread &&other) noexcept -> Thread &
{
	if (this != &other) {
		if (joinable())
			join();
		m_handle = other.m_handle;
		other.m_handle = nullptr;
	}
	return *this;
}

Thread::~Thread()
{
	if (joinable())
		join();
}

auto Thread::joinable() const noexcept -> bool { return m_handle != nullptr; }

auto Thread::join() noexcept -> void
{
	if (!joinable() || !commonlib_platform_thread_join(m_handle))
		panic("Could not join thread");
	m_handle = nullptr;
}

auto Thread::detach() noexcept -> void
{
	if (!joinable() || !commonlib_platform_thread_detach(m_handle))
		panic("Could not detach thread");
	m_handle = nullptr;
}

namespace {
thread_local ThreadPool *running_pool { nullptr };
}

ThreadPool::ThreadPool(usize workers)
{
	if (workers == 0)
		panic("Thread pool requires at least one worker");

	m_workers = new Thread[workers];
	for (; m_worker_count < workers; ++m_worker_count) {
		auto *handle { commonlib_platform_thread_start(worker_entry, this) };
		if (handle == nullptr) {
			shutdown();
			delete[] m_workers;
			panic("Could not start thread pool worker");
		}
		m_workers[m_worker_count] = Thread { handle };
	}
}

ThreadPool::~ThreadPool()
{
	shutdown();
	delete[] m_workers;
}

auto ThreadPool::enqueue(detail::ThreadTask *task) noexcept -> bool
{
	ScopedMutex guard { m_mutex };
	if (!m_accepting)
		return false;

	if (m_last != nullptr)
		m_last->next = task;
	else
		m_first = task;
	m_last = task;
	m_work_ready.notify_one();
	return true;
}

auto ThreadPool::wait_idle() noexcept -> void
{
	if (running_pool == this)
		panic("A thread pool worker cannot wait for its own pool");

	ScopedMutex guard { m_mutex };
	m_idle.wait(
	    guard, [&] noexcept { return m_first == nullptr && m_active == 0; });
}

auto ThreadPool::shutdown() noexcept -> void
{
	if (running_pool == this)
		panic("A thread pool worker cannot shut down its own pool");

	ScopedMutex shutdown_guard { m_shutdown_mutex };
	{
		ScopedMutex guard { m_mutex };
		if (!m_accepting)
			return;
		m_accepting = false;
		m_work_ready.notify_all();
	}

	for (usize i { 0 }; i < m_worker_count; ++i)
		m_workers[i].join();
}

auto ThreadPool::worker_entry(void *context) noexcept -> void *
{
	auto *pool { static_cast<ThreadPool *>(context) };
	running_pool = pool;
	pool->work();
	running_pool = nullptr;
	return nullptr;
}

auto ThreadPool::work() noexcept -> void
{
	for (;;) {
		detail::ThreadTask *task;
		{
			ScopedMutex guard { m_mutex };
			m_work_ready.wait(guard,
			    [&] noexcept { return m_first != nullptr || !m_accepting; });
			if (m_first == nullptr)
				return;

			task = m_first;
			m_first = task->next;
			if (m_first == nullptr)
				m_last = nullptr;
			++m_active;
		}

		task->run();

		ScopedMutex guard { m_mutex };
		--m_active;
		if (m_first == nullptr && m_active == 0)
			m_idle.notify_all();
	}
}

}
