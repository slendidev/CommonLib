#include <gtest/gtest.h>

#include <thread>

import CommonLib;

TEST(Sync, MutexSerializesContendingThreads)
{
	CL::Mutex mutex;
	int count { 0 };
	auto increment = [&] {
		for (int i { 0 }; i < 1000; ++i) {
			CL::ScopedMutex guard { mutex };
			++count;
		}
	};

	std::thread first { increment };
	std::thread second { increment };
	increment();
	first.join();
	second.join();

	EXPECT_EQ(count, 3000);
	ASSERT_TRUE(mutex.try_lock());
	mutex.unlock();
}

TEST(Sync, FutexObservesChangesBeforeAndDuringWait)
{
	CL::Futex value;
	CL::Semaphore ready;
	std::thread waiter { [&] {
		ready.release();
		value.wait(0);
		EXPECT_EQ(value.load(), 1u);
	} };

	ready.acquire();
	value.store(1);
	value.wake_one();
	waiter.join();
	value.wait(0);
}

TEST(Sync, ConditionVariableReacquiresMutexAndRechecksPredicate)
{
	CL::Mutex mutex;
	CL::ConditionVariable condition;
	CL::Semaphore ready;
	bool done { false };
	std::thread waiter { [&] {
		CL::ScopedMutex guard { mutex };
		ready.release();
		condition.wait(guard, [&] { return done; });
		EXPECT_TRUE(done);
	} };

	ready.acquire();
	{
		CL::ScopedMutex guard { mutex };
		done = true;
	}
	condition.notify_all();
	waiter.join();
}

TEST(Sync, ConditionVariableWakesOneThenAllQueuedWaiters)
{
	CL::Mutex mutex;
	CL::ConditionVariable condition;
	CL::Semaphore ready;
	CL::Semaphore completed;
	auto wait = [&] {
		CL::ScopedMutex guard { mutex };
		ready.release();
		condition.wait(guard);
		completed.release();
	};

	std::thread first { wait };
	std::thread second { wait };
	ready.acquire();
	ready.acquire();
	{
		CL::ScopedMutex guard { mutex };
		condition.notify_one();
	}
	completed.acquire();
	EXPECT_FALSE(completed.try_acquire());

	condition.notify_all();
	first.join();
	second.join();
	EXPECT_TRUE(completed.try_acquire());
}

TEST(Sync, SemaphoreAcquiresMultipleReleasedPermits)
{
	CL::Semaphore permits;
	CL::Semaphore ready;
	auto acquire = [&] {
		ready.release();
		permits.acquire();
	};

	std::thread first { acquire };
	std::thread second { acquire };
	ready.acquire();
	ready.acquire();
	permits.release(3);
	first.join();
	second.join();

	EXPECT_TRUE(permits.try_acquire());
	EXPECT_FALSE(permits.try_acquire());
}
