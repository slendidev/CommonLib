extern "C" bool commonlib_platform_monotonic_now(unsigned long long *) noexcept
{
	return false;
}

extern "C" bool commonlib_platform_unix_seconds(long long *) noexcept
{
	return false;
}
