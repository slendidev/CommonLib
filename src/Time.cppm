export module CommonLib:Time;

import :Types;
import :Option;

extern "C" bool commonlib_platform_monotonic_now(
    unsigned long long *value) noexcept;
extern "C" bool commonlib_platform_unix_seconds(long long *value) noexcept;

export namespace CL::time {

struct Duration {
	u64 nanoseconds { };
	constexpr auto milliseconds() const -> u64 { return nanoseconds / 1000000; }
	constexpr auto seconds() const -> f64
	{
		return static_cast<f64>(nanoseconds) / 1e9;
	}
};

struct Instant {
	u64 nanoseconds { };
	constexpr auto elapsed_since(Instant earlier) const -> Duration
	{
		return { nanoseconds >= earlier.nanoseconds
			    ? nanoseconds - earlier.nanoseconds
			    : 0 };
	}
};

inline auto monotonic_now() -> Option<Instant>
{
	unsigned long long value { };
	if (!commonlib_platform_monotonic_now(&value))
		return { };
	return Instant { static_cast<u64>(value) };
}

// Unix epoch seconds, including dates before 1970.
inline auto unix_seconds() -> Option<i64>
{
	long long value { };
	if (!commonlib_platform_unix_seconds(&value))
		return { };
	return static_cast<i64>(value);
}

}
