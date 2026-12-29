export module CommonLib:PathView;

import :PathOps;
import :StringView;
import :Types;

export namespace CL {

/// @brief A borrowed view of a slash-separated path.
struct PathView : detail::PathViewOps<PathView, PathView> {
	constexpr PathView() = default;

	constexpr PathView(char const *path)
	    : m_path(path)
	{
	}

	constexpr PathView(StringView path)
	    : m_path(path)
	{
	}

	constexpr auto as_string() const -> StringView { return m_path; }
	constexpr auto data() const -> char const * { return m_path.data(); }
	constexpr auto size() const -> usize { return m_path.size(); }

	friend constexpr auto operator<=>(PathView lhs, PathView rhs)
	{
		return lhs.compare(rhs);
	}

	friend constexpr auto operator==(PathView lhs, PathView rhs) -> bool
	{
		return lhs.compare(rhs) == 0;
	}

	friend constexpr auto to_hash(PathView path) -> usize
	{
		return path.hash();
	}

private:
	StringView m_path;
};

constexpr auto format_display(PathView value, auto &formatter, StringView spec)
{
	return format_display(value.as_string(), formatter, spec);
}

constexpr auto format_debug(PathView value, auto &formatter, StringView spec)
{
	return format_debug(value.as_string(), formatter, spec);
}

} // namespace CL
