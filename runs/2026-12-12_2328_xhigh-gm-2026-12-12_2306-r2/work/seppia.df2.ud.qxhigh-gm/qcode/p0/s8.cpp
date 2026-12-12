// Thread-safe LRU cache (C++17) with plain-assert unit tests.
#include <atomic>
#include <cassert>
#include <cstddef>
#include <iostream>
#include <list>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Fixed-capacity LRU cache. Every public member locks the same mutex, so one
// instance may be shared by any number of threads. get() copies the value out
// under the lock, so no caller can hold a reference put()/erase() invalidates.
template <typename Key, typename Value>
class LruCache {
 public:
  using Item = std::pair<Key, Value>;
  using ItemList = std::list<Item>;
  explicit LruCache(std::size_t capacity) : capacity_(capacity) {}

  // Copy of the mapped value, or nullopt when the key is absent.
  std::optional<Value> get(const Key& key) {
    std::lock_guard<std::mutex> lock(mu_);
    auto it = map_.find(key);
    if (it == map_.end()) return std::nullopt;
    items_.splice(items_.begin(), items_, it->second);  // mark most recent
    return it->second->second;
  }

  // Insert or update; evicts the least recently used entry when full.
  void put(const Key& key, const Value& value) {
    std::lock_guard<std::mutex> lock(mu_);
    if (capacity_ == 0) return;
    if (auto it = map_.find(key); it != map_.end()) {  // update: no eviction
      it->second->second = value;
      items_.splice(items_.begin(), items_, it->second);
      return;
    }
    if (items_.size() >= capacity_) evictLeastRecent();
    items_.emplace_front(key, value);
    map_.emplace(key, items_.begin());
  }

  // Remove a key; returns false when the key was not present.
  bool erase(const Key& key) {
    std::lock_guard<std::mutex> lock(mu_);
    auto it = map_.find(key);
    if (it == map_.end()) return false;
    items_.erase(it->second);
    map_.erase(it);
    return true;
  }

  std::size_t size() const {
    std::lock_guard<std::mutex> lock(mu_);
    return map_.size();
  }

  // Keys from most to least recently used; makes eviction order testable.
  std::vector<Key> keys() const {
    std::lock_guard<std::mutex> lock(mu_);
    std::vector<Key> out;
    out.reserve(items_.size());
    for (const Item& item : items_) out.push_back(item.first);
    return out;
  }

 private:
  void evictLeastRecent() {  // caller already holds mu_
    map_.erase(items_.back().first);
    items_.pop_back();
  }
  const std::size_t capacity_;
  mutable std::mutex mu_;
  ItemList items_;  // front = most recent, back = least recent
  std::unordered_map<Key, ItemList::iterator> map_;
};

static void testBasicGetPut() {
  LruCache<int, int> cache(2);
  assert(!cache.get(42).has_value());
  cache.put(1, 10); cache.put(2, 20);
  assert(cache.size() == 2);
  assert(cache.get(1).value() == 10 && cache.get(2).value() == 20);
  cache.put(3, 30);  // full -> least recently used key 1 is evicted
  assert(!cache.get(1).has_value() && cache.get(3).value() == 30 && cache.size() == 2);
}

static void testUpdateExistingKey() {
  LruCache<std::string, int> cache(3);
  cache.put("a", 1); cache.put("b", 2);
  cache.put("a", 100);  // update: no growth, and "a" becomes most recent
  assert(cache.size() == 2);
  assert(cache.keys() == std::vector<std::string>{"a", "b"});
  assert(cache.get("a").value() == 100);
  cache.put("c", 3); cache.put("d", 4);  // full -> "b", now the oldest, goes
  assert(!cache.get("b").has_value() && cache.get("a").value() == 100);
  assert(cache.get("c").value() == 3 && cache.size() == 3);
}

static void testEvictionOrder() {
  LruCache<int, int> cache(3);
  cache.put(1, 10); cache.put(2, 20); cache.put(3, 30);
  assert(cache.keys() == std::vector<int>{3, 2, 1});  // 1 is the oldest
  assert(cache.get(1).value() == 10 && cache.keys() == std::vector<int>{1, 3, 2});
  cache.put(4, 40);  // full -> 2 is evicted
  assert(cache.keys() == std::vector<int>{4, 1, 3} && !cache.get(2).has_value());
  assert(cache.get(3).value() == 30);  // the read makes 3 the most recent
  cache.put(5, 50);  // so 1 is the next victim
  assert(cache.keys() == std::vector<int>{5, 3, 4} && !cache.get(1).has_value());
  cache.put(1, 100);  // an evicted key can be inserted again
  assert(cache.keys() == std::vector<int>{1, 5, 3} && cache.get(1).value() == 100);
}

static void testCapacityZeroAndOne() {
  LruCache<int, int> zero(0); zero.put(1, 1);
  assert(zero.size() == 0 && !zero.get(1).has_value());  // stores nothing
  LruCache<int, int> one(1);
  one.put(1, 1);
  assert(one.keys() == std::vector<int>{1});
  one.put(2, 2);
  assert(!one.get(1).has_value() && one.keys() == std::vector<int>{2});
}

static void testErase() {
  LruCache<int, int> cache(3);
  cache.put(1, 1); cache.put(2, 2); cache.put(3, 3);
  assert(cache.erase(2));
  assert(!cache.erase(2));  // a second erase is a no-op
  assert(!cache.get(2).has_value() && cache.size() == 2);
  cache.put(4, 4); cache.put(5, 5);  // full -> 1, the oldest, is evicted
  assert(cache.keys() == std::vector<int>{5, 4, 3});
  assert(!cache.erase(1));  // gone through eviction, so erase reports false
  assert(cache.get(3).value() == 3 && cache.get(4).value() == 4);
  cache.erase(3); cache.put(3, 33);  // re-insert after erase
  assert(cache.get(3).value() == 33 && cache.size() == 3);
}

// Four threads at a time. Phase 1 gives each thread a private key range and
// enough capacity that nothing is evicted, so every read must observe the
// write its own thread just made. Phase 2 points the same threads at a tiny
// cache, forcing concurrent eviction and erasure; a stored value always
// equals its own key, so a mismatching hit would mean a lost update or a race.
static void testConcurrentAccess() {
  constexpr int kThreads = 4;
  constexpr int kPerThread = 2000;
  constexpr std::size_t kHotCapacity = 8;
  std::atomic<int> mismatches{0};
  auto runAll = [&](auto&& body) {  // spawn kThreads workers, then join them
    std::vector<std::thread> workers;
    workers.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t) workers.emplace_back(body, t);
    for (auto& worker : workers) worker.join();
  };
  {  // Phase 1: disjoint keys, no eviction
    LruCache<int, int> cache(kThreads * kPerThread);
    runAll([&](int t) {
      for (int i = 0; i < kPerThread; ++i) {
        const int key = t * kPerThread + i;
        cache.put(key, key * 3);
        const auto value = cache.get(key);
        if (!value.has_value() || value.value() != key * 3)
          mismatches.fetch_add(1, std::memory_order_relaxed);
        if (i % 101 == 0) { cache.erase(key); cache.put(key, key * 3); }
      }
    });
    assert(cache.size() == std::size_t(kThreads) * kPerThread);
  }
  {  // Phase 2: shared hot keys, constant eviction
    LruCache<int, int> hot(kHotCapacity);
    runAll([&](int t) {
      for (int i = 0; i < kPerThread; ++i) {
        const int key = (i * 7 + t) % 32;
        hot.put(key, key);
        if (auto value = hot.get(key); value.has_value() && value.value() != key)
          mismatches.fetch_add(1, std::memory_order_relaxed);
        if (i % 50 == 0) hot.erase(key);
      }
    });
    assert(hot.size() <= kHotCapacity);
    assert(mismatches.load() == 0);
  }
}

int main() {
  testBasicGetPut(); testUpdateExistingKey(); testEvictionOrder();
  testCapacityZeroAndOne(); testErase(); testConcurrentAccess();
  std::cout << "all LRU cache tests passed\n";
  return 0;
}
