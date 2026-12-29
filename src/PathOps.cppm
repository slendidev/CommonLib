module;

#include <compare>

export module CommonLib:PathOps;

import :ArrayList;
import :Iterator;
import :Option;
import :String;
import :StringView;
import :TypeTraits;
import :Types;
import :UtilityBase;

export namespace CL {

struct Path;

enum class PathComponentKind {
	Root,
	CurrentDirectory,
	ParentDirectory,
	Normal
};

struct PathComponent {
	PathComponentKind kind;
	StringView text;

	friend constexpr auto operator==(
	    PathComponent const &, PathComponent const &) -> bool = default;
};

/// @brief Iterates significant path components in either direction.
struct PathComponents : Iterator<PathComponents> {
	constexpr explicit PathComponents(StringView text)
	    : m_text(text)
	    , m_end(text.size())
	{
	}

	constexpr auto next() -> Option<PathComponent>
	{
		while (m_start < m_end) {
			usize start = m_start++;
			if (m_text.data()[start] == '/') {
				if (start == 0)
					return PathComponent { PathComponentKind::Root,
						m_text.substring(0, 1) };
				continue;
			}

			while (m_start < m_end && m_text.data()[m_start] != '/')
				++m_start;
			auto component = classify(start, m_start);
			if (component)
				return component;
		}
		return { };
	}

	constexpr auto next_back() -> Option<PathComponent>
	{
		while (m_start < m_end) {
			usize end = m_end--;
			if (m_text.data()[m_end] == '/') {
				if (m_end == 0)
					return PathComponent { PathComponentKind::Root,
						m_text.substring(0, 1) };
				continue;
			}

			while (m_end > m_start && m_text.data()[m_end - 1] != '/')
				--m_end;
			auto component = classify(m_end, end);
			if (component)
				return component;
		}
		return { };
	}

	/// @brief The remaining path with ignored edge components trimmed.
	constexpr auto remaining() const -> StringView
	{
		auto front = *this;
		auto back = *this;
		auto const first = front.next();
		auto const last = back.next_back();
		if (!first || !last)
			return { };

		usize length
		    = static_cast<usize>(last->text.data() - first->text.data())
		    + last->text.size();
		return StringView(first->text.data(), length);
	}

private:
	constexpr auto classify(usize start, usize end) const
	    -> Option<PathComponent>
	{
		auto text = m_text.substring(start, end - start);
		if (text == ".") {
			if (start == 0)
				return PathComponent { PathComponentKind::CurrentDirectory,
					text };
			return { };
		}
		if (text == "..")
			return PathComponent { PathComponentKind::ParentDirectory, text };
		return PathComponent { PathComponentKind::Normal, text };
	}

	StringView m_text;
	usize m_start { };
	usize m_end;
};

namespace detail {

/// @brief Shared lexical operations for an owning path and its borrowed view.
template<typename Derived, typename View, typename Owner = Path>
struct PathViewOps {
	constexpr auto is_empty() const -> bool { return self().size() == 0; }

	constexpr auto is_absolute() const -> bool
	{
		return !is_empty() && self().data()[0] == '/';
	}

	constexpr auto is_relative() const -> bool { return !is_absolute(); }

	constexpr auto has_root() const -> bool { return is_absolute(); }

	constexpr auto has_trailing_sep() const -> bool
	{
		return !is_empty() && self().data()[self().size() - 1] == '/';
	}

	constexpr auto trim_trailing_sep() const & -> View
	{
		usize end = self().size();
		while (end > 1 && self().data()[end - 1] == '/')
			--end;
		return self().as_string().substring(0, end);
	}
	auto trim_trailing_sep() const && -> View
	requires(!IsSameV<Derived, View>) = delete;

	constexpr auto components() const & -> PathComponents
	{
		return PathComponents(self().as_string());
	}
	auto components() const && -> PathComponents
	requires(!IsSameV<Derived, View>) = delete;

	auto iter() const &
	{
		return components().map(
		    [](PathComponent component) { return component.text; });
	}
	auto iter() const &&
	requires(!IsSameV<Derived, View>) = delete;

	struct Ancestors : Iterator<Ancestors> {
		Option<View> current;

		constexpr auto next() -> Option<View>
		{
			auto const result = current;
			if (result)
				current = result->parent();
			return result;
		}
	};

	constexpr auto ancestors() const & -> Ancestors
	{
		return Ancestors { .current = View(self().as_string()) };
	}
	auto ancestors() const && -> Ancestors
	requires(!IsSameV<Derived, View>) = delete;

	constexpr auto parent() const & -> Option<View>
	{
		auto parts = components();
		auto const last = parts.next_back();
		if (!last || last->kind == PathComponentKind::Root)
			return { };
		return View(parts.remaining());
	}
	auto parent() const && -> Option<View>
	requires(!IsSameV<Derived, View>) = delete;

	constexpr auto file_name() const & -> Option<StringView>
	{
		auto parts = components();
		auto const last = parts.next_back();
		if (!last || last->kind != PathComponentKind::Normal)
			return { };
		return last->text;
	}
	auto file_name() const && -> Option<StringView>
	requires(!IsSameV<Derived, View>) = delete;

	constexpr auto file_stem() const & -> Option<StringView>
	{
		return file_name().map([](StringView name) {
			return name.substring(0, extension_start(name));
		});
	}
	auto file_stem() const && -> Option<StringView>
	requires(!IsSameV<Derived, View>) = delete;

	constexpr auto file_prefix() const & -> Option<StringView>
	{
		return file_name().map([](StringView name) {
			usize end = 1;
			while (end < name.size() && name.data()[end] != '.')
				++end;
			return name.substring(0, end);
		});
	}
	auto file_prefix() const && -> Option<StringView>
	requires(!IsSameV<Derived, View>) = delete;

	/// @brief Get the extension without its leading dot, if present.
	constexpr auto file_extension() const & -> Option<StringView>
	{
		auto const name = file_name();
		if (!name)
			return { };
		usize start = extension_start(*name);
		if (start == name->size())
			return { };
		return name->substring(start + 1);
	}
	auto file_extension() const && -> Option<StringView>
	requires(!IsSameV<Derived, View>) = delete;

	constexpr auto filename() const & -> View
	{
		return file_name().unwrap_or(StringView { });
	}
	auto filename() const && -> View
	requires(!IsSameV<Derived, View>) = delete;

	constexpr auto parent_path() const & -> View
	{
		return parent().unwrap_or(is_absolute() ? View("/") : View());
	}
	auto parent_path() const && -> View
	requires(!IsSameV<Derived, View>) = delete;

	constexpr auto stem() const & -> StringView
	{
		return file_stem().unwrap_or(StringView { });
	}
	auto stem() const && -> StringView
	requires(!IsSameV<Derived, View>) = delete;

	/// @brief Get the extension including its leading dot, or an empty
	/// view.
	constexpr auto extension() const & -> StringView
	{
		auto name = filename().as_string();
		return name.substring(extension_start(name));
	}
	auto extension() const && -> StringView
	requires(!IsSameV<Derived, View>) = delete;

	constexpr auto strip_prefix(View prefix) const & -> Option<View>
	{
		auto parts = components();
		auto expected = prefix.components();
		while (auto const component = expected.next()) {
			auto const actual = parts.next();
			if (!actual || *actual != *component)
				return { };
		}
		return View(parts.remaining());
	}
	auto strip_prefix(View) const && -> Option<View>
	requires(!IsSameV<Derived, View>) = delete;

	constexpr auto starts_with(View prefix) const -> bool
	{
		return strip_prefix(prefix).is_some();
	}

	constexpr auto trim_prefix(View prefix) const & -> View
	{
		return strip_prefix(prefix).unwrap_or(View(self().as_string()));
	}
	auto trim_prefix(View) const && -> View
	requires(!IsSameV<Derived, View>) = delete;

	constexpr auto ends_with(View suffix) const -> bool
	{
		auto parts = components();
		auto expected = suffix.components();
		while (auto const component = expected.next_back()) {
			auto const actual = parts.next_back();
			if (!actual || *actual != *component)
				return false;
		}
		return true;
	}

	constexpr auto to_path() const -> Owner
	{
		return Owner(View(self().as_string()));
	}

	constexpr auto join(View other) const -> Owner
	{
		auto result = to_path();
		result.push(other);
		return result;
	}

	constexpr auto with_file_name(View name) const -> Owner
	{
		auto result = to_path();
		result.set_file_name(name);
		return result;
	}

	constexpr auto with_extension(StringView extension) const -> Owner
	{
		auto result = to_path();
		result.set_extension(extension);
		return result;
	}

	constexpr auto with_added_extension(StringView extension) const -> Owner
	{
		auto result = to_path();
		result.add_extension(extension);
		return result;
	}

	constexpr auto with_trailing_sep() const -> Owner
	{
		auto result = to_path();
		result.push_trailing_sep();
		return result;
	}

	constexpr auto normalize_lexically() const -> Option<Owner>
	{
		ArrayList<StringView> names;
		auto parts = components();
		while (auto const component = parts.next()) {
			if (component->kind == PathComponentKind::Normal) {
				names.push(component->text);
			} else if (component->kind == PathComponentKind::ParentDirectory) {
				if (names.is_empty())
					return { };
				names.pop();
			}
		}

		String normalized(is_absolute() ? "/" : "");
		for (usize i = 0; i < names.size(); ++i) {
			if (i != 0)
				normalized.append('/');
			normalized.append(names[i]);
		}
		return Owner(move(normalized));
	}

protected:
	constexpr auto compare(View rhs) const -> std::strong_ordering
	{
		auto left = components();
		auto right = rhs.components();
		while (auto const a = left.next()) {
			auto const b = right.next();
			if (!b)
				return std::strong_ordering::greater;
			if (auto order = a->kind <=> b->kind; order != 0)
				return order;
			if (auto order = a->text <=> b->text; order != 0)
				return order;
		}
		return right.next() ? std::strong_ordering::less
		                    : std::strong_ordering::equal;
	}

	/// @brief Hash significant components using the same rules as equality.
	constexpr auto hash() const -> usize
	{
		usize hash = 5381;
		auto parts = components();
		while (auto const component = parts.next()) {
			hash = hash * 33 + static_cast<usize>(component->kind);
			for (usize i = 0; i < component->text.size(); ++i)
				hash = hash * 33
				    + static_cast<unsigned char>(component->text.data()[i]);
			hash = hash * 33 + component->text.size();
		}
		return hash;
	}

private:
	constexpr auto self() const -> Derived const &
	{
		return static_cast<Derived const &>(*this);
	}

	static constexpr auto extension_start(StringView name) -> usize
	{
		if (name == "..")
			return name.size();

		for (usize end = name.size(); end > 1; --end) {
			if (name.data()[end - 1] == '.')
				return end - 1;
		}
		return name.size();
	}
};

} // namespace detail

} // namespace CL
