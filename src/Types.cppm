export module CommonLib:Types;

export {
	using uint = unsigned int;

	using u8 = unsigned char;
	using u16 = unsigned short;
	using u32 = unsigned int;
#if defined(_WIN32)
	using u64 = unsigned long long;
#else
	using u64 = unsigned long;
#endif

	using i8 = signed char;
	using i16 = short;
	using i32 = int;
#if defined(_WIN32)
	using i64 = long long;
#else
	using i64 = long;
#endif

	using f32 = float;
	using f64 = double;

	using uptr = unsigned long;
	using usize = decltype(sizeof(0));

	using nullptr_t = decltype(nullptr);
}
