#include <gtest/gtest.h>

import CommonLib;

TEST(Thread, MovesJoinsAndDetaches)
{
	int result { 0 };
	auto first { CL::Thread::spawn([&] { result = 42; }) };
	auto moved { CL::move(first) };
	EXPECT_FALSE(first.joinable());
	ASSERT_TRUE(moved.joinable());
	moved.join();
	EXPECT_FALSE(moved.joinable());
	EXPECT_EQ(result, 42);

	CL::Arc<CL::Semaphore> finished { 0 };
	auto detached { CL::Thread::spawn(
		[finished]() mutable { finished->release(); }) };
	detached.detach();
	EXPECT_FALSE(detached.joinable());
	finished->acquire();
}

TEST(Thread, DestructorJoins)
{
	int result { 0 };
	{
		auto thread { CL::Thread::spawn([&] { result = 7; }) };
	}
	EXPECT_EQ(result, 7);
}

TEST(ThreadPool, WorkersRunConcurrentlyAndWaitIdleIncludesActiveJobs)
{
	CL::Semaphore started;
	CL::Semaphore proceed;
	CL::Atomic<int> result { 0 };
	CL::ThreadPool pool { 2 };

	for (int i { 0 }; i < 2; ++i) {
		EXPECT_TRUE(pool.submit([&, value = CL::Box<int> { 21 }] {
			started.release();
			proceed.acquire();
			result.fetch_add(*value);
		}));
	}
	started.acquire();
	started.acquire();

	auto idle { CL::Thread::spawn([&] {
		pool.wait_idle();
		EXPECT_EQ(result.load(), 42);
	}) };
	proceed.release(2);
	idle.join();
}

TEST(ThreadPool, ConcurrentShutdownDrainsAcceptedJobsAndRejectsLaterJobs)
{
	CL::Atomic<int> accepted { 0 };
	CL::Atomic<int> ran { 0 };
	CL::ThreadPool pool { 3 };
	auto submit = [&] {
		for (int i { 0 }; i < 200; ++i) {
			if (pool.submit([&] { ran.fetch_add(1); }))
				accepted.fetch_add(1);
		}
	};

	submit();
	auto producer { CL::Thread::spawn(submit) };
	auto closer { CL::Thread::spawn([&] { pool.shutdown(); }) };
	pool.shutdown();
	closer.join();
	producer.join();

	EXPECT_EQ(ran.load(), accepted.load());
	EXPECT_FALSE(pool.submit([] { ADD_FAILURE(); }));
}

TEST(Sync, ReadWriteLockAllowsConcurrentReadersAndExcludesWriter)
{
	CL::ReadWriteLock lock;
	CL::Semaphore reading;
	CL::Semaphore release;
	int value { 0 };
	auto reader { CL::Thread::spawn([&] {
		CL::ScopedReadLock guard { lock };
		reading.release();
		release.acquire();
		EXPECT_EQ(value, 0);
	}) };
	reading.acquire();

	EXPECT_FALSE(lock.try_lock());
	if (lock.try_lock_shared())
		lock.unlock_shared();
	else
		ADD_FAILURE() << "A second reader should be able to acquire the lock";

	auto writer { CL::Thread::spawn([&] {
		CL::ScopedWriteLock guard { lock };
		value = 1;
		EXPECT_FALSE(lock.try_lock_shared());
	}) };
	release.release();
	reader.join();
	writer.join();
	EXPECT_EQ(value, 1);
}

TEST(Sync, BarrierReusesPhasesAndPublishesParticipantsWrites)
{
	constexpr int phases { 40 };
	CL::Barrier barrier { 3 };
	CL::Atomic<int> leaders { 0 };
	int values[3] { };
	auto participate = [&](int id) {
		for (int phase { 1 }; phase <= phases; ++phase) {
			values[id] = phase;
			if (barrier.arrive_and_wait())
				leaders.fetch_add(1);
			for (auto value : values)
				EXPECT_EQ(value, phase);
			barrier.arrive_and_wait();
		}
	};

	auto first { CL::Thread::spawn([&] { participate(0); }) };
	auto second { CL::Thread::spawn([&] { participate(1); }) };
	participate(2);
	first.join();
	second.join();

	EXPECT_EQ(leaders.load(), phases);
}
