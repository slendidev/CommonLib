export module CommonLib:Path;

import :Errors;
import :PathOps;
import :PathView;
import :Result;
import :String;
import :StringView;
import :Types;
import :UtilityBase;

export namespace CL {

/// @brief An owning slash-separated path backed by a String.
struct Path : detail::PathViewOps<Path, PathView> {
	constexpr Path() = default;

	constexpr explicit Path(char const *path)
	    : m_path(path)
	{
	}

	constexpr explicit Path(PathView path)
	    : m_path(path.as_string())
	{
	}

	constexpr explicit Path(String path)
	    : m_path(move(path))
	{
	}

	static constexpr auto make(PathView path = { }) -> Result<Path, Errors>
	{
		auto result = String::make(path.as_string());
		if (result.is_err())
			return Result<Path, Errors>::Err(result.unwrap_err());
		return Result<Path, Errors>::Ok(Path(move(result.unwrap())));
	}

	constexpr auto c_str() const -> char const *
	{
		return m_path.c_str() ? m_path.c_str() : "";
	}

	constexpr auto data() const -> char const * { return c_str(); }
	constexpr auto size() const -> usize { return m_path.size(); }

	constexpr auto view() const & -> PathView { return as_string(); }

	constexpr auto view() const && -> PathView = delete;

	constexpr operator PathView() const & { return view(); }
	constexpr operator PathView() const && = delete;

	constexpr auto as_string() const & -> StringView
	{
		return StringView(data(), size());
	}
	constexpr auto as_string() const && -> StringView = delete;

	constexpr auto into_string() && -> String { return move(m_path); }
	constexpr auto capacity() const -> usize { return m_path.capacity(); }
	constexpr auto clear() -> void { m_path.clear(); }

	/// @brief Append a relative path, or replace this path with an absolute
	/// path.
	constexpr auto push(PathView other) -> void
	{
		if (other.is_empty())
			return;
		if (is_empty() || other.is_absolute()) {
			m_path = String(other.as_string());
			return;
		}

		// A borrowed suffix may refer to this path's storage.
		String suffix(other.as_string());
		if (!has_trailing_sep())
			m_path.append('/');
		m_path.append(suffix.view());
	}

	constexpr auto pop() -> bool
	{
		auto const base = parent();
		if (!base)
			return false;
		m_path = String(base->as_string());
		return true;
	}

	constexpr auto set_file_name(PathView name) -> void
	{
		Path result(file_name() ? parent_path() : view());
		result.push(name);
		*this = move(result);
	}

	/// @brief Replace the extension, or remove it when the argument is
	/// empty.
	constexpr auto set_extension(StringView extension) -> bool
	{
		return change_extension(extension, false);
	}

	constexpr auto add_extension(StringView extension) -> bool
	{
		return change_extension(extension, true);
	}

	constexpr auto push_trailing_sep() -> void
	{
		if (!is_empty() && !has_trailing_sep())
			m_path.append('/');
	}

	constexpr auto pop_trailing_sep() -> bool
	{
		auto trimmed = view().trim_trailing_sep();
		if (trimmed.size() == size())
			return false;
		m_path = String(trimmed.as_string());
		return true;
	}

	constexpr auto set_trailing_sep(bool enabled) -> void
	{
		if (enabled)
			push_trailing_sep();
		else
			pop_trailing_sep();
	}

	constexpr auto operator/=(PathView other) -> Path &
	{
		push(other);
		return *this;
	}

	friend constexpr auto operator/(Path const &path, PathView other) -> Path
	{
		return path.join(other);
	}

	constexpr auto operator==(PathView other) const -> bool
	{
		return compare(other) == 0;
	}

	constexpr auto operator==(Path const &other) const -> bool
	{
		return compare(other.view()) == 0;
	}

	constexpr auto operator<=>(PathView other) const { return compare(other); }
	constexpr auto operator<=>(Path const &other) const
	{
		return compare(other.view());
	}

	friend constexpr auto to_hash(Path const &path) -> usize
	{
		return path.hash();
	}

private:
	constexpr auto change_extension(StringView extension, bool append) -> bool
	{
		auto const name = file_name();
		if (!name)
			return false;
		for (usize i = 0; i < extension.size(); ++i) {
			if (extension.data()[i] == '/')
				return false;
		}
		if (append && extension.is_empty())
			return true;

		auto retained = append ? *name : stem();
		usize start = static_cast<usize>(retained.data() - data());
		String result(StringView(data(), start + retained.size()));
		if (!extension.is_empty()) {
			result.append('.');
			result.append(extension);
		}
		m_path = move(result);
		return true;
	}

	String m_path;
};

constexpr auto format_display(
    Path const &value, auto &formatter, StringView spec)
{
	return format_display(value.view(), formatter, spec);
}

constexpr auto format_debug(Path const &value, auto &formatter, StringView spec)
{
	return format_debug(value.view(), formatter, spec);
}

} // namespace CL
