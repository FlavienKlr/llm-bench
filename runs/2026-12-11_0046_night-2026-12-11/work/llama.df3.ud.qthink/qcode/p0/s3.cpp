// Thread-safe LRU cache (C++17).  Build: g++ -std=c++17 -pthread -O2 lru.cpp
#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

namespace lru {
// Least-Recently-Used cache guarded by a single mutex.  Entries live in a
// std::list ordered most-recently-used first; the map points into that list.
template <typename Key, typename Value>
class Cache {
 public:
  explicit Cache(std::size_t capacity) : capacity_(capacity) {}

  Cache(const Cache&) = delete;             // the cache owns a mutex
  Cache& operator=(const Cache&) = delete;

  // Inserts or overwrites `key` as the most recently used entry, then evicts
  // least-recently-used entries until size() <= capacity().
  void put(const Key& key, const Value& value) {
    if (capacity_ == 0) return;
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = map_.find(key);
    if (it != map_.end()) {
      it->second->second = value;
      list_.splice(list_.begin(), list_, it->second);
      return;
    }
    list_.emplace_front(key, value);
    map_.emplace(key, list_.begin());
    while (list_.size() > capacity_) {
      map_.erase(list_.back().first);
      list_.pop_back();
      ++evictions_;
    }
  }

  // Value stored for `key` (also marks it most recently used), else nullopt.
  std::optional<Value> get(const Key& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = map_.find(key);
    if (it == map_.end()) return std::nullopt;
    list_.splice(list_.begin(), list_, it->second);
    return it->second->second;
  }

  // Removes `key`; returns true when the key was present.
  bool erase(const Key& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = map_.find(key);
    if (it == map_.end()) return false;
    list_.erase(it->second);
    map_.erase(it);
    return true;
  }

  std::size_t size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return list_.size();
  }
  std::size_t capacity() const { return capacity_; }
  std::size_t evictions() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return evictions_;
  }

  // Keys, most recently used first (lets the tests verify eviction order).
  std::vector<Key> order() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<Key> out;
    out.reserve(list_.size());
    for (const Entry& e : list_) out.push_back(e.first);
    return out;
  }

 private:
  using Entry = std::pair<Key, Value>;
  using ListIt = typename std::list<Entry>::iterator;
  std::list<Entry> list_;                    // front == most recent
  std::unordered_map<Key, ListIt> map_;
  const std::size_t capacity_;
  mutable std::mutex mutex_;
  std::size_t evictions_ = 0;
};
}  // namespace lru

// Compares cache.order() with an expected most-recently-used-first sequence.
// Doing it here keeps the commas inside braces away from the assert() macro.
template <typename Key, typename Value>
bool order_is(const lru::Cache<Key, Value>& c, std::vector<Key> expected) {
  return c.order() == expected;
}

namespace {
using lru::Cache;

void test_basic_put_get() {
  Cache<int, std::string> c(3);
  assert(c.capacity() == 3 && c.size() == 0 && !c.get(1).has_value());
  c.put(1, "one"); c.put(2, "two");
  assert(c.size() == 2 && c.evictions() == 0);
  assert(c.get(1).value_or("one") == "one");
  assert(c.get(2).value_or("") == "two");
  assert(order_is(c, std::vector<int>{2, 1}));  // 1 was read last
}

void test_eviction_order() {
  Cache<int, int> c(3);
  c.put(1, 10); c.put(2, 20); c.put(3, 30);
  assert(order_is(c, std::vector<int>{3, 2, 1}));
  assert(c.get(1).value_or(-1) == 10);   // 1 becomes MRU -> {1, 3, 2}
  assert(order_is(c, std::vector<int>{1, 3, 2}));
  c.put(4, 40);                          // key 2 is the LRU victim
  assert(order_is(c, std::vector<int>{4, 1, 3}));
  assert(!c.get(2).has_value() && c.size() == 3 && c.evictions() == 1);
  c.put(4, 44); c.put(1, 11);            // overwrites must not evict
  assert(c.size() == 3 && c.evictions() == 1);
  assert(c.get(4).value_or(-1) == 44 && c.get(1).value_or(-1) == 11);
  assert(c.get(3).value_or(-1) == 30);
}

void test_update_existing_key() {
  Cache<std::string, int> c(2);
  c.put("a", 1); c.put("b", 2);
  c.put("a", 11);                        // update in place, not an insert
  assert(c.size() == 2 && c.evictions() == 0);
  assert(order_is(c, std::vector<std::string>{"a", "b"}));
  assert(c.get("a").value_or(0) == 11);
  c.put("c", 3);                         // size 3 -> evicts LRU "b"
  assert(order_is(c, std::vector<std::string>{"c", "a"}));
  assert(!c.get("b").has_value() && c.get("a").value_or(0) == 11);
}

void test_erase() {
  Cache<int, int> c(3);
  c.put(1, 1); c.put(2, 2); c.put(3, 3);
  assert(c.erase(2));
  assert(!c.get(2).has_value() && c.size() == 2);
  assert(!c.erase(99));                  // absent key returns false
  assert(order_is(c, std::vector<int>{3, 1}));
  c.put(4, 4);                           // erase freed a slot: no eviction
  assert(c.get(1).value_or(-1) == 1 && c.evictions() == 0);
  c.put(5, 5);                           // size 4 -> evicts LRU key 3
  assert(!c.get(3).has_value() && c.evictions() == 1);
  assert(order_is(c, std::vector<int>{5, 1, 4}));
}

void test_capacity_edge_cases() {
  Cache<int, int> zero(0); zero.put(1, 1);
  assert(zero.size() == 0 && !zero.get(1).has_value());
  Cache<int, int> one(1);
  one.put(1, 1); one.put(2, 2);
  assert(one.size() == 1 && one.get(2).value_or(-1) == 2);
  assert(!one.get(1).has_value() && one.evictions() == 1);
  Cache<int, int> full(1000);
  for (int i = 0; i < 1000; ++i) full.put(i, i);
  assert(full.size() == 1000 && full.evictions() == 0);
  full.put(1000, 1000);                  // evicts key 0
  assert(full.size() == 1000 && full.evictions() == 1);
  assert(!full.get(0).has_value() && full.get(999).value_or(-1) == 999);
}

void test_concurrent_access() {
  constexpr std::size_t kCapacity = 64;
  constexpr int kThreads = 4, kIters = 4000, kKeys = kThreads * kIters;
  Cache<int, int> cache(kCapacity);  // invariant: key k is always 2 * k
  std::vector<std::thread> workers;
  workers.reserve(kThreads);
  for (int t = 0; t < kThreads; ++t) {
    workers.emplace_back([&cache, t] {
      for (int i = 0; i < kIters; ++i) {
        const int key = t * kIters + i;            // this thread's own key
        cache.put(key, key * 2);
        cache.put(t, t * 2);                       // hot keys, all threads
        const int probe = (key * 31 + 7) % kKeys;  // a foreign key
        auto v = cache.get(probe);
        if (v.has_value()) assert(v.value_or(-1) == probe * 2);
        if (i % 5 == 0) cache.erase(key);
        assert(cache.size() <= kCapacity);         // must always hold
      }
    });
  }
  for (auto& w : workers) w.join();
  assert(cache.size() <= kCapacity);
  assert(cache.evictions() > 0);       // eviction ran under contention
}
}  // namespace

int main() {
  test_basic_put_get(); test_eviction_order(); test_update_existing_key();
  test_erase(); test_capacity_edge_cases(); test_concurrent_access();
  return 0;  // every assert held
}
