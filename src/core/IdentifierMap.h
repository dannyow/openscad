#pragma once

#include <cstddef>
#include <iterator>
#include <utility>
#include <vector>

#include "core/Identifier.h"

/*
 * Open-addressed map from interned name to T, for the tables the interpreter
 * probes on every call.
 *
 * Identifiers carry a dense index assigned when the name was interned, which
 * doubles as a perfect hash while the table has room, so a lookup is one
 * cache line and a pointer compare. That matters most for the misses: a
 * builtin call walks past the file scope on its way to the builtin table, and
 * instantiating a BOSL2-heavy model does that 14M times.
 *
 * A default-constructed Identifier -- the empty name, which nothing can be
 * called -- marks an unused slot.
 */
template <typename T>
class IdentifierMap
{
public:
  IdentifierMap() = default;

  const T *find(const Identifier& name) const
  {
    if (table.empty()) return nullptr;
    const size_t mask = table.size() - 1;
    for (size_t i = name.index() & mask;; i = (i + 1) & mask) {
      const auto& slot = table[i];
      if (slot.first.empty()) return nullptr;
      if (slot.first == name) return &slot.second;
    }
  }

  T *find(const Identifier& name)
  {
    return const_cast<T *>(const_cast<const IdentifierMap *>(this)->find(name));
  }

  void insert_or_assign(const Identifier& name, T value)
  {
    if ((count + 1) * 2 > table.size()) {
      grow();
    }

    const size_t mask = table.size() - 1;
    for (size_t i = name.index() & mask;; i = (i + 1) & mask) {
      auto& slot = table[i];
      if (slot.first == name) {
        slot.second = std::move(value);
        return;
      }
      if (slot.first.empty()) {
        slot.first = name;
        slot.second = std::move(value);
        ++count;
        return;
      }
    }
  }

  // Keeps the existing entry if the name is already present, matching
  // std::unordered_map::emplace.
  void emplace(const Identifier& name, T value)
  {
    if (find(name)) return;
    insert_or_assign(name, std::move(value));
  }

  size_t size() const { return count; }

  /*
   * Iteration over the occupied slots, in table order.
   *
   * The table is open-addressed and mostly empty by construction, so a bare
   * vector iterator would hand out the holes. This one steps over them. Order
   * follows the interned index and is not the insertion order -- callers that
   * need a sequence have one already, in the AST lists.
   *
   * This exists for the few places that ask the scope what it defines, such as
   * the editor's autocomplete. It is not on any hot path.
   */
  class const_iterator
  {
  public:
    using Slot = std::pair<Identifier, T>;
    using iterator_category = std::forward_iterator_tag;
    using value_type = Slot;
    using reference = const Slot&;
    using pointer = const Slot *;
    using difference_type = std::ptrdiff_t;

    const_iterator(typename std::vector<Slot>::const_iterator position,
                   typename std::vector<Slot>::const_iterator last)
      : position(position), last(last)
    {
      skipEmpty();
    }

    reference operator*() const { return *position; }
    pointer operator->() const { return &*position; }

    const_iterator& operator++()
    {
      ++position;
      skipEmpty();
      return *this;
    }

    bool operator==(const const_iterator& other) const { return position == other.position; }
    bool operator!=(const const_iterator& other) const { return position != other.position; }

  private:
    void skipEmpty()
    {
      while (position != last && position->first.empty()) {
        ++position;
      }
    }

    typename std::vector<Slot>::const_iterator position;
    typename std::vector<Slot>::const_iterator last;
  };

  const_iterator begin() const { return {table.begin(), table.end()}; }
  const_iterator end() const { return {table.end(), table.end()}; }

private:
  static constexpr size_t initial_capacity = 8;

  void grow()
  {
    std::vector<std::pair<Identifier, T>> old(table.empty() ? initial_capacity : table.size() * 2);
    table.swap(old);
    const size_t mask = table.size() - 1;
    for (auto& entry : old) {
      if (entry.first.empty()) continue;
      for (size_t i = entry.first.index() & mask;; i = (i + 1) & mask) {
        if (table[i].first.empty()) {
          table[i] = std::move(entry);
          break;
        }
      }
    }
  }

  std::vector<std::pair<Identifier, T>> table;
  size_t count{0};
};
