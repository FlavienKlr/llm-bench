// Thread-safe LRU cache (C++17). Build: g++ -std=c++17 -pthread lru_cache.cpp
#include <atomic>
#include <cassert>
#include <cstddef>
#include <iostream>
#include <list>
#include <mutex>
#include <optional>
#include <random>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Fixed-capacity LRU cache; every public method locks, so it is thread-safe.
template <typename K, typename V>
class LruCache {
 public:
  explicit LruCache(std::size_t capacity) : capacity_(capacity) {}

  // Returns the value for key if present, marking it most recently used.
  std::optional<V> get(const K& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = index_.find(key);
    if (it == index_.end()) return std::nullopt;
    order_.splice(order_.begin(), order_, it->second);  // promote to MRU
    return it->second->second;
  }

  // Inserts or updates key, evicting the least recently used entry if full.
  void put(const K& key, const V& value) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (capacity_ == 0) return;
    if (auto hit = index_.find(key); hit != index_.end()) {
      hit->second->second = value;  // update in place, no growth
      order_.splice(order_.begin(), order_, hit->second);
      return;
    }
    if (order_.size() >= capacity_) {  // drop the LRU entry at the back
      index_.erase(order_.back().first);
      order_.pop_back();
    }
    order_.emplace_front(key, value);
    index_[key] = order_.begin();
  }

  // Removes key; returns true if it was present.
  bool erase(const K& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = index_.find(key);
    if (it == index_.end()) return false;
    order_.erase(it->second);
    index_.erase(it);
    return true;
  }

  std::size_t size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return order_.size();
  }
  std::size_t capacity() const { return capacity_; }

  // Keys, most recently used first (used by the tests below).
  std::vector<K> keysMRUFirst() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<K> out;
    for (const auto& kv : order_) out.push_back(kv.first);
    return out;
  }

  // Verifies the list/map invariants; checked after the concurrent test.
  bool consistent() const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (order_.size() != index_.size()) return false;
    for (const auto& kv : order_) {
      auto it = index_.find(kv.first);
      if (it == index_.end() || it->second->first != kv.first) return false;
    }
    return true;
  }

 private:
  using Node = std::pair<K, V>;
  mutable std::mutex mutex_;
  const std::size_t capacity_;
  std::list<Node> order_;  // front = MRU, back = LRU
  std::unordered_map<K, typename std::list<Node>::iterator> index_;
};

namespace {

void testEvictionOrder() {
  LruCache<int, std::string> c(3);
  c.put(1, "one"); c.put(2, "two"); c.put(3, "three");
  assert(c.size() == 3 && c.capacity() == 3);
  assert(c.get(1).value() == "one");                    // 1 becomes MRU
  assert(c.keysMRUFirst() == std::vector<int>({1, 3, 2}));
  c.put(4, "four");                                     // cache full: evict 2
  assert(!c.get(2).has_value() && c.keysMRUFirst() == std::vector<int>({4, 1, 3}));
  assert(c.get(4).value() == "four" && c.get(3).value() == "three");
  c.put(5, "five");                                     // evicts LRU key 1
  assert(!c.get(1).has_value() && c.get(3) && c.get(4) && c.get(5));
  assert(c.keysMRUFirst() == std::vector<int>({5, 4, 3}));
  assert(c.size() == 3 && c.consistent());
}

void testUpdateExistingKey() {
  LruCache<int, int> c(2);
  c.put(1, 10); c.put(2, 20);
  c.put(1, 11);                      // update: no growth, 1 becomes MRU
  assert(c.size() == 2 && c.get(1).value() == 11);
  assert(c.keysMRUFirst() == std::vector<int>({1, 2}));
  c.put(3, 30);                      // full again: evicts LRU key 2
  assert(!c.get(2).has_value());
  assert(c.get(1).value() == 11 && c.get(3).value() == 30 && c.consistent());
}

void testErase() {
  LruCache<int, int> c(3);
  c.put(1, 1); c.put(2, 2); c.put(3, 3);
  assert(c.erase(2) && !c.erase(2));
  assert(c.size() == 2 && !c.get(2).has_value());
  assert(c.keysMRUFirst() == std::vector<int>({3, 1}));
  c.put(4, 4); c.put(5, 5);          // fills up, evicting LRU key 1
  assert(!c.get(1).has_value() && c.get(3) && c.get(4) && c.get(5));
  assert(c.size() == 3 && c.consistent());
}

void testEdgeCases() {
  LruCache<int, int> none(0);        // zero capacity stores nothing
  none.put(1, 1);
  assert(none.size() == 0 && !none.get(1).has_value() && !none.erase(1));
  LruCache<std::string, int> one(1);
  one.put("a", 1); one.put("b", 2);  // capacity 1 keeps only the newest key
  assert(one.size() == 1 && !one.get("a").has_value() && one.get("b").value() == 2);
  assert(!one.get("missing").has_value() && one.consistent());
}

void testConcurrentAccess() {
  constexpr std::size_t kThreads = 4, kKeysPerThread = 200;
  constexpr int kOps = 20000;
  // Capacity covers every key used below, so nothing is evicted and the final
  // contents stay predictable; the focus here is safe concurrent access.
  LruCache<int, int> cache(kThreads * kKeysPerThread);
  std::vector<std::unordered_map<int, int>> models(kThreads);
  std::atomic<int> mismatches{0};
  std::vector<std::thread> threads;
  for (std::size_t t = 0; t < kThreads; ++t) {
    threads.emplace_back([&cache, &models, &mismatches, t] {
      std::unordered_map<int, int> model;
      std::mt19937 rng(0x9E37u + static_cast<unsigned>(t) * 1013u);
      const int base = static_cast<int>(t * kKeysPerThread);
      for (int i = 0; i < kOps; ++i) {
        const int key = base + static_cast<int>(rng() % kKeysPerThread);
        const int value = static_cast<int>(t) * 1000000 + i;
        switch (rng() % 4) {
          case 0: case 1: cache.put(key, value); model[key] = value; break;
          case 2: {
            auto got = cache.get(key), it = model.find(key);
            if (got.has_value() != (it != model.end()) ||
                (got.has_value() && got.value() != it->second)) ++mismatches;
            break;
          }
          default: cache.erase(key); model.erase(key); break;
        }
        if (cache.size() > cache.capacity()) ++mismatches;
      }
      model.swap(models[t]);
    });
  }
  for (auto& th : threads) th.join();
  assert(mismatches.load() == 0);
  assert(cache.consistent());
  std::size_t expected = 0;
  for (std::size_t t = 0; t < kThreads; ++t)
    for (const auto& kv : models[t]) {
      ++expected;
      auto got = cache.get(kv.first);
      assert(got.has_value() && got.value() == kv.second);
    }
  assert(cache.size() == expected);
}

}  // namespace

int main() {
  testEvictionOrder();
  testUpdateExistingKey();
  testErase();
  testEdgeCases();
  testConcurrentAccess();
  assert(LruCache<int, int>(4).consistent());
  std::cout << "All LRU cache tests passed.\n";
  return 0;
}
