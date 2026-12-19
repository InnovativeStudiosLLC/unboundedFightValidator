#pragma once
// Insertion-ordered containers. The TypeScript engine iterates plain objects and Sets, and both keep
// insertion order. Reports depend on that order, so the port needs the same behaviour.
// Lookups are linear: every map here holds a handful of entries.

#include <algorithm>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ub {

template <class V>
class OrderedMap {
 public:
  using Item = std::pair<std::string, V>;

  V* find(std::string_view k) {
    for (auto& it : items_) if (it.first == k) return &it.second;
    return nullptr;
  }
  const V* find(std::string_view k) const {
    for (const auto& it : items_) if (it.first == k) return &it.second;
    return nullptr;
  }
  bool contains(std::string_view k) const { return find(k) != nullptr; }

  // JS `obj[k] = v`: an existing key keeps its position, a new key goes to the end.
  V& operator[](std::string_view k) {
    if (V* v = find(k)) return *v;
    items_.emplace_back(std::string(k), V{});
    return items_.back().second;
  }
  void set(std::string_view k, V v) { (*this)[k] = std::move(v); }

  bool erase(std::string_view k) {
    auto it = std::find_if(items_.begin(), items_.end(), [&](const Item& i) { return i.first == k; });
    if (it == items_.end()) return false;
    items_.erase(it);
    return true;
  }

  bool empty() const { return items_.empty(); }
  std::size_t size() const { return items_.size(); }
  auto begin() { return items_.begin(); }
  auto end() { return items_.end(); }
  auto begin() const { return items_.begin(); }
  auto end() const { return items_.end(); }

 private:
  std::vector<Item> items_;
};

// JS Set<string>: add keeps an existing member where it is; delete + add moves it to the end.
class OrderedSet {
 public:
  bool has(std::string_view k) const { return std::find(items_.begin(), items_.end(), k) != items_.end(); }
  void add(std::string_view k) { if (!has(k)) items_.emplace_back(k); }
  bool erase(std::string_view k) {
    auto it = std::find(items_.begin(), items_.end(), k);
    if (it == items_.end()) return false;
    items_.erase(it);
    return true;
  }
  bool empty() const { return items_.empty(); }
  const std::vector<std::string>& items() const { return items_; }
  auto begin() const { return items_.begin(); }
  auto end() const { return items_.end(); }

 private:
  std::vector<std::string> items_;
};

}  // namespace ub
