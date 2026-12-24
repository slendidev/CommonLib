module;

#include <new>

export module CommonLib:TreeMap;

import :Errors;
import :InitializerList;
import :Iterator;
import :Option;
import :Result;
import :Types;
import :UtilityBase;

export {
	namespace CL {

	template<typename K, typename V> struct TreeMap {
		struct Entry {
			K const key;
			V value;
		};

	private:
		struct Node {
			Entry entry;
			Node *left { nullptr };
			Node *right { nullptr };
			Node *parent { nullptr };
			int height { 1 };

			Node(K key, V value, Node *parent)
			    : entry { move(key), move(value) }
			    , parent { parent }
			{
			}
		};

		static auto minimum(Node *node) -> Node *
		{
			if (node)
				while (node->left)
					node = node->left;
			return node;
		}

		static auto maximum(Node *node) -> Node *
		{
			if (node)
				while (node->right)
					node = node->right;
			return node;
		}

		static auto successor(Node *node) -> Node *
		{
			if (node->right)
				return minimum(node->right);
			auto *parent = node->parent;
			while (parent && node == parent->right) {
				node = parent;
				parent = parent->parent;
			}
			return parent;
		}

		static auto predecessor(Node *node) -> Node *
		{
			if (node->left)
				return maximum(node->left);
			auto *parent = node->parent;
			while (parent && node == parent->left) {
				node = parent;
				parent = parent->parent;
			}
			return parent;
		}

	public:
		struct Iter : Iterator<Iter> {
			Node *front { nullptr };
			Node *back { nullptr };

			auto next() -> Option<Entry &>
			{
				if (!front)
					return { };
				auto *node = front;
				if (front == back)
					front = back = nullptr;
				else
					front = successor(front);
				return node->entry;
			}

			auto next_back() -> Option<Entry &>
			{
				if (!back)
					return { };
				auto *node = back;
				if (front == back)
					front = back = nullptr;
				else
					back = predecessor(back);
				return node->entry;
			}
		};

		struct ConstIter : Iterator<ConstIter> {
			Node *front { nullptr };
			Node *back { nullptr };

			auto next() -> Option<Entry const &>
			{
				if (!front)
					return { };
				auto *node = front;
				if (front == back)
					front = back = nullptr;
				else
					front = successor(front);
				return node->entry;
			}

			auto next_back() -> Option<Entry const &>
			{
				if (!back)
					return { };
				auto *node = back;
				if (front == back)
					front = back = nullptr;
				else
					back = predecessor(back);
				return node->entry;
			}
		};

		TreeMap() = default;
		TreeMap(InitializerList<Entry> init)
		{
			for (auto const &entry : init)
				insert_or_replace(entry.key, entry.value);
		}
		TreeMap(TreeMap const &other)
		{
			auto it = other.iter();
			while (auto entry = it.next())
				insert_or_replace(entry->key, entry->value);
		}
		TreeMap(TreeMap &&other)
		    : m_root { other.m_root }
		    , m_size { other.m_size }
		{
			other.m_root = nullptr;
			other.m_size = 0;
		}
		~TreeMap() { clear(); }

		auto operator=(TreeMap const &other) -> TreeMap &
		{
			if (this != &other) {
				TreeMap copy(other);
				*this = move(copy);
			}
			return *this;
		}
		auto operator=(TreeMap &&other) -> TreeMap &
		{
			if (this != &other) {
				clear();
				m_root = other.m_root;
				m_size = other.m_size;
				other.m_root = nullptr;
				other.m_size = 0;
			}
			return *this;
		}

		auto iter() -> Iter
		{
			return { .front = minimum(m_root), .back = maximum(m_root) };
		}
		auto iter() const -> ConstIter
		{
			return { .front = minimum(m_root), .back = maximum(m_root) };
		}

		auto size() const -> usize { return m_size; }
		auto is_empty() const -> bool { return m_size == 0; }

		auto clear() -> void
		{
			destroy(m_root);
			m_root = nullptr;
			m_size = 0;
		}

		auto contains(K const &key) const -> bool
		{
			return find(key) != nullptr;
		}

		auto get(K const &key) -> Option<V &>
		{
			auto *node = find(key);
			if (!node)
				return { };
			return node->entry.value;
		}
		auto get(K const &key) const -> Option<V const &>
		{
			auto const *node = find(key);
			if (!node)
				return { };
			return node->entry.value;
		}

		auto insert(K key, V value) -> Result<void, Errors>
		{
			if (find(key))
				return Result<void, Errors>::Err(
				    ErrorsV::TreeMapDuplicateKeyError { });
			m_root = insert_node(m_root, nullptr, move(key), move(value));
			++m_size;
			return Result<void, Errors>::Ok();
		}

		auto insert_or_replace(K key, V value) -> void
		{
			if (auto *node = find(key)) {
				node->entry.value = move(value);
				return;
			}
			m_root = insert_node(m_root, nullptr, move(key), move(value));
			++m_size;
		}

		auto remove(K const &key) -> Option<V>
		{
			auto *node = find(key);
			if (!node)
				return { };
			auto value = move(node->entry.value);
			m_root = erase_node(m_root, key);
			--m_size;
			return Option<V>(move(value));
		}

	private:
		static auto height(Node *n) -> int { return n ? n->height : 0; }

		static auto update(Node *n) -> void
		{
			auto l = height(n->left), r = height(n->right);
			n->height = 1 + (l > r ? l : r);
		}

		static auto rotate_left(Node *n) -> Node *
		{
			auto *r = n->right;
			r->parent = n->parent;
			n->right = r->left;
			if (n->right)
				n->right->parent = n;
			r->left = n;
			n->parent = r;
			update(n);
			update(r);
			return r;
		}

		static auto rotate_right(Node *n) -> Node *
		{
			auto *l = n->left;
			l->parent = n->parent;
			n->left = l->right;
			if (n->left)
				n->left->parent = n;
			l->right = n;
			n->parent = l;
			update(n);
			update(l);
			return l;
		}

		static auto balance(Node *n) -> Node *
		{
			update(n);
			if (height(n->left) - height(n->right) > 1) {
				if (height(n->left->right) > height(n->left->left))
					n->left = rotate_left(n->left);
				return rotate_right(n);
			}
			if (height(n->right) - height(n->left) > 1) {
				if (height(n->right->left) > height(n->right->right))
					n->right = rotate_right(n->right);
				return rotate_left(n);
			}
			return n;
		}

		static auto insert_node(Node *n, Node *parent, K key, V value) -> Node *
		{
			if (!n)
				return new Node(move(key), move(value), parent);
			if (key < n->entry.key)
				n->left = insert_node(n->left, n, move(key), move(value));
			else
				n->right = insert_node(n->right, n, move(key), move(value));
			return balance(n);
		}

		static auto detach_min(Node *n, Node *&min) -> Node *
		{
			if (!n->left) {
				min = n;
				auto *right = n->right;
				if (right)
					right->parent = n->parent;
				return right;
			}
			n->left = detach_min(n->left, min);
			return balance(n);
		}

		static auto erase_node(Node *n, K const &key) -> Node *
		{
			if (key < n->entry.key)
				n->left = erase_node(n->left, key);
			else if (n->entry.key < key)
				n->right = erase_node(n->right, key);
			else {
				auto *left = n->left;
				auto *right = n->right;
				auto *parent = n->parent;
				delete n;
				if (!right) {
					if (left)
						left->parent = parent;
					return left;
				}
				Node *min = nullptr;
				right = detach_min(right, min);
				min->parent = parent;
				min->left = left;
				min->right = right;
				if (left)
					left->parent = min;
				if (right)
					right->parent = min;
				return balance(min);
			}
			return balance(n);
		}

		auto find(K const &key) const -> Node *
		{
			auto *n = m_root;
			while (n) {
				if (key < n->entry.key)
					n = n->left;
				else if (n->entry.key < key)
					n = n->right;
				else
					return n;
			}
			return nullptr;
		}

		static auto destroy(Node *n) -> void
		{
			if (!n)
				return;
			destroy(n->left);
			destroy(n->right);
			delete n;
		}

		Node *m_root { nullptr };
		usize m_size { 0 };
	};
	}
}
