#include <vector>

import CommonLib;

using namespace CL;

enum class DemoFlags : u8 {
	Read = 1 << 0,
	Write = 1 << 1,
	Exec = 1 << 2,
};

struct DemoPoint {
	int x;
	int y;
};

auto format_display(DemoPoint const &point, Formatter &formatter,
    StringView spec) -> FormatResult
{
	if (spec.is_empty())
		return format_to(formatter.writer(), "({}, {})", point.x, point.y);
	if (spec == "csv")
		return format_to(formatter.writer(), "{},{}", point.x, point.y);
	return formatter.invalid();
}

auto format_debug(DemoPoint const &point, Formatter &formatter, StringView spec)
    -> FormatResult
{
	if (spec == "csv")
		return format_to(
		    formatter.writer(), "DemoPoint({},{})", point.x, point.y);
	if (!spec.is_empty())
		return formatter.invalid();
	return format_to(
	    formatter.writer(), "DemoPoint {{ x: {}, y: {} }}", point.x, point.y);
}

auto main() -> int
{
	static_assert(IsIntegralV<int>);
	static_assert(IsFloatingPointV<double>);
	static_assert(IsTypeListV<TypeList<int, char>>);
	static_assert(TypeListSizeV<TypeList<int, char, bool>> == 3);
	static_assert(SameAs<TypeListAtT<1, TypeList<int, char, bool>>, char>);

	CL::println("CommonLib demo");
	CL::println("Colors: {} and {}", Color<>::blue(), Color { 0x662f2f80u });
	auto formatted { CL::format("display: {} debug: {:?} hex: {:08x}",
		DemoPoint { 3, 5 }, DemoPoint { 3, 5 }, 42) };
	CL::println("{}", formatted.c_str());
	CL::println("csv: {}", CL::format("{:csv}", DemoPoint { 3, 5 }).c_str());
	auto formatted_values { CL::format("{:?} {} {:?} {} {}", String("hello"),
		StringView("world"), 'x', true, ErrorsV::InvalidIndex { }) };
	CL::println("{}", formatted_values.c_str());

	auto aligned_down { Memory::align_down<usize>(37, 8) };
	auto aligned_up { Memory::align_up<usize>(37, 8) };
	auto overlaps { Memory::ranges_overlap<usize>(0, 8, 4, 8) };
	auto contains { Memory::range_contains<usize>(0, 16, 4, 4) };
	CL::println(
	    "memory: {} {} {} {}", aligned_down, aligned_up, overlaps, contains);

	CL::println("math: {:.1} {} {}", Math::ceil(3.2), Math::div_ceil(7, 3),
	    Math::median3(9, 3, 5));

	int raw_array[] { 1, 2, 3 };
	Array<int, 3> fixed_array(raw_array);
	Span<int> raw_span(raw_array, 3);
	CL::print("array:");
	for (usize i { }; i < fixed_array.size(); ++i)
		CL::print(" {}", fixed_array[i]);
	CL::println(" span={}", raw_span.size());

	ArrayList<int> numbers;
	numbers.push(10);
	numbers.push(20);
	numbers.emplace(30);
	CL::print("arraylist:");
	numbers.iter().for_each([](int &value) { CL::print(" {}", value); });
	CL::println(" size={} span={}", numbers.size(), numbers.span().size());

	LinkedList<int> linked { 4, 5, 6 };
	linked.push(7);
	CL::print("linkedlist:");
	linked.iter().for_each([](int &value) { CL::print(" {}", value); });
	auto first_linked { linked.first() };
	auto last_linked { linked.last() };
	CL::println(" first={} last={}", first_linked ? *first_linked : -1,
	    last_linked ? *last_linked : -1);

	String text { "hello world" };
	StringView view { text.c_str() };
	FixedString<32> fixed { view };
	fixed += "!";
	CL::println("string: {} view={} fixed={}", text.c_str(), view.size(),
	    fixed.c_str());
	CL::println(
	    "string starts_with hello: {}", text.starts_with(StringView("hello")));
	CL::println(
	    "string contains world: {}", text.contains(StringView("world")));
	CL::println("substring: {}", text.substring(6).data());

	usize rune_count { 0 };
	view.iter().for_each([&](Rune) { ++rune_count; });
	CL::println("string runes: {}", rune_count);

	Option<int> maybe { 42 };
	Option<int> empty { };
	CL::println("option: {} {}", maybe.unwrap_or(-1), empty.unwrap_or(7));

	auto ok_result { Result<int, String>::Ok(99) };
	auto err_result { Result<int, String>::Err(String("boom")) };
	CL::println("result ok={} err={}", ok_result.unwrap(),
	    err_result.unwrap_err().c_str());

	Variant<int, String, double> variant { String("variant") };
	CL::print("variant: ");
	variant.visit([](auto const &value) {
		using Value = RemoveConstRef<decltype(value)>;
		if constexpr (SameAs<Value, String>)
			CL::print("{}", value.c_str());
		else if constexpr (SameAs<Value, double>)
			CL::print("{:.1}", value);
		else
			CL::print("{}", value);
	});
	CL::println();

	Flags<DemoFlags> flags { DemoFlags::Read, DemoFlags::Exec };
	CL::println("flags: {} {} {}", static_cast<unsigned>(flags.raw()),
	    flags.contains(DemoFlags::Write), flags.contains(DemoFlags::Read));

	HashMap<String, int> map;
	map.insert_or_replace(String("one"), 1);
	map.insert_or_replace(String("two"), 2);
	auto duplicate { map.insert(String("one"), 11) };
	auto one_value { map.get(String("one")) };
	CL::println("hashmap: {} {} {}", map.size(), map.contains(String("two")),
	    one_value ? *one_value : -1);
	if (!duplicate) {
		auto erased { ErasedError::from(duplicate.unwrap_err()) };
		CL::println("hashmap duplicate: {}", erased.message().data());
	}

	BitArray<16> bits;
	bits.set(3);
	bits.toggle(4);
	bits.set_range(8, 3);
	CL::println("bitarray: {} {} {}", bits.test(3), bits.test(4),
	    bits.find_first_set().unwrap_or(usize(-1)));

	BitList bit_list;
	bit_list.push(true);
	bit_list.push(false);
	bit_list.push(true);
	auto bit_pop { bit_list.pop() };
	CL::println("bitlist: {} {}", bit_list.size(), bit_pop.unwrap_or(false));

	MpscQueue<int, 8> queue;
	queue.push_blocking(7);
	queue.push_blocking(9);
	CL::print("queue:");
	while (auto value { queue.try_pop() })
		CL::print(" {}", *value);
	CL::println();

	Function<int(int)> doubler { [](int value) { return value * 2; } };
	CL::println("function: {}", doubler(21));

	Box<Pair<int, int>> boxed { 3, 4 };
	Rc<Pair<int, int>> shared { 5, 6 };
	Arc<Pair<int, int>> atomic_shared { 7, 8 };
	auto shared_copy = shared;
	auto atomic_shared_copy = atomic_shared;
	CL::println("box: {},{}", boxed->first, boxed->second);
	CL::println("rc: {} {}", shared.ref_count(), shared_copy.ref_count());
	CL::println("arc: {} {}", atomic_shared.ref_count(),
	    atomic_shared_copy.ref_count());

	Atomic<int> atomic_value { 10 };
	atomic_value.fetch_add(5);
	CL::println("atomic: {}", atomic_value.load());

	SpinLock spin_lock;
	int guarded { 0 };
	{
		ScopedSpinLock guard { spin_lock };
		guarded = 123;
	}
	CL::println("sync: {}", guarded);

	auto filtered {
		range(8)
		    .filter([](int value) { return value % 2 == 0; })
		    .collect<ArrayList>(),
	};
	CL::print("range/filter:");
	filtered.iter().for_each([](int &value) { CL::print(" {}", value); });
	CL::println();

	auto reversed { range(0, 5).rev().collect<ArrayList>() };
	CL::print("range/rev:");
	reversed.iter().for_each([](int &value) { CL::print(" {}", value); });
	CL::println();

	CL::println("iterator: {} {} {}",
	    range(4)
	        .map([](int value) { return value + 1; })
	        .collect<ArrayList>()
	        .size(),
	    range(4).every([](int value) { return value < 4; }),
	    range(4).any([](int value) { return value == 3; }));

	std::vector<int> values { 1, 2, 3 };
	auto borrowed {
		borrow_iter(values),
	};
	if (auto first { borrowed.next() })
		*first += 10;
	auto doubled_values {
		borrow_iter(values.begin(), values.end())
		    .map([](int &value) { return value * 2; })
		    .collect<ArrayList>(),
	};
	CL::print("std::vector borrow:");
	doubled_values.iter().for_each([](int &value) { CL::print(" {}", value); });
	CL::println(" first={}", values.front());

	CL::println("done'd");
}
