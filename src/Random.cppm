export module CommonLib:Random;

import :Types;
import :Platform;

export namespace CL {

// Not suitable for cryptography.
struct Random {
	explicit constexpr Random(u64 seed)
	    : m_state { seed }
	{
	}

	constexpr auto next() -> u64
	{
		m_state += 0x9e3779b97f4a7c15ULL;
		auto value { m_state };
		value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9ULL;
		value = (value ^ (value >> 27)) * 0x94d049bb133111ebULL;
		return value ^ (value >> 31);
	}

	// Uniform integer in [0, bound), using rejection sampling.
	constexpr auto below(u64 bound) -> u64
	{
		if (!bound)
			panic("Random bound must be positive");
		auto threshold { (u64 { 0 } - bound) % bound };
		for (;;) {
			auto value { next() };
			if (value >= threshold)
				return value % bound;
		}
	}

	constexpr auto unit() -> f64
	{
		return static_cast<f64>(next() >> 11) * 0x1p-53;
	}

private:
	u64 m_state;
};

}
