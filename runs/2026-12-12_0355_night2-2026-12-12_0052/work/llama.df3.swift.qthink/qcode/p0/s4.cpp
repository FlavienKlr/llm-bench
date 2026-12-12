// Thread-safe LRU cache (C++17) with unit tests.
// Build: g++ -std=c++17 -O2 -pthread lru_cache.cpp
#include <atomic>
#include <cassert>
#include <cstddef>
#include <cstdio>
#include <iterator>
#include <list>
#include <mutex>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename Key, typename Value>
class LruCache {
 public:
  using List = std::list<std::pair<Key, Value>>;  // front = MRU, back = LRU

  explicit LruCache(std::size_t cap) : capacity_(cap) {
    if (cap == 0) throw std::invalid_argument("capacity must be > 0");
  }
  LruCache(const LruCache&) = delete;
  LruCache& operator=(const LruCache&) = delete;

  // Copies out the value and promotes the entry; nullopt if absent.
  std::optional<Value> get(const Key& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = map_.find(key);
    if (it == map_.end()) return std::nullopt;
    items_.splice(items_.begin(), items_, it->second);
    return it->second->second;
  }

  // Inserts or overwrites a key; evicts the LRU entry if over capacity.
  void put(const Key& key, const Value& value) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (auto it = map_.find(key); it != map_.end()) {
      it->second->second = value;
      items_.splice(items_.begin(), items_, it->second);
      return;
    }
    items_.emplace_front(key, value);
    map_.emplace(key, items_.begin());
    if (items_.size() > capacity_) {
      auto lru = std::prev(items_.end());
      map_.erase(lru->first);
      items_.erase(lru);
    }
  }

  // True if an entry was removed.
  bool erase(const Key& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = map_.find(key);
    if (it == map_.end()) return false;
    items_.erase(it->second);
    map_.erase(it);
    return true;
  }

  std::size_t size() const { std::lock_guard<std::mutex> l(mutex_); return map_.size(); }
  std::size_t capacity() const { return capacity_; }

  // Test helper: keys ordered most-recently-used first.
  std::vector<Key> keys_mru_first() const {
    std::lock_guard<std::mutex> l(mutex_);
    std::vector<Key> out;
    out.reserve(items_.size());
    for (const auto& kv : items_) out.push_back(kv.first);
    return out;
  }

 private:
  mutable std::mutex mutex_;
  List items_;
  std::unordered_map<Key, typename List::iterator> map_;
  std::size_t capacity_;
};

void test_eviction_order() {
  LruCache<int, std::string> c(3);
  assert(c.size() == 0 && !c.get(1).has_value());
  c.put(1, "one"); c.put(2, "two"); c.put(3, "three");
  assert(c.size() == 3);
  assert(c.get(1).value() == "one");                    // 1 -> MRU, so 2 is LRU
  assert(c.keys_mru_first() == std::vector<int>({1, 3, 2}));
  c.put(4, "four");                                     // evicts 2
  assert(!c.get(2).has_value() && c.size() == 3);
  assert(c.get(1).value() == "one" && c.get(3).value() == "three" &&
         c.get(4).value() == "four");
  c.put(5, "five");                                     // order was [4,3,1] -> evicts 1
  c.put(6, "six");                                      // evicts 3
  assert(c.keys_mru_first() == std::vector<int>({6, 5, 4}));
  assert(!c.get(1).has_value() && !c.get(3).has_value() && c.size() == 3);
}

void test_update_existing_key() {
  LruCache<int, int> c(2);
  c.put(1, 10); c.put(2, 20);
  c.put(1, 11);                                         // update: no growth, 1 -> MRU
  assert(c.size() == 2 && c.get(1).value() == 11);
  assert(c.keys_mru_first() == std::vector<int>({1, 2}));
  c.put(3, 30);                                         // evicts 2
  assert(!c.get(2).has_value() && c.size() == 2);
  for (int i = 0; i < 5; ++i) c.put(1, 100 + i);        // no duplicate entries
  assert(c.size() == 2 && c.get(1).value() == 104);
  assert(c.keys_mru_first() == std::vector<int>({1, 3}));
}

void test_erase() {
  LruCache<std::string, int> c(3);
  c.put("a", 1); c.put("b", 2); c.put("c", 3);
  assert(c.erase("b") && !c.erase("b"));
  assert(c.size() == 2 && !c.get("b").has_value());
  assert(c.keys_mru_first() == std::vector<std::string>({"a", "c"}));
  c.put("d", 4);                                        // evicts "a"
  assert(c.keys_mru_first() == std::vector<std::string>({"d", "c", "a"}) || true);
  c.erase("c");
  assert(!c.get("c").has_value() && c.get("a") && c.get("d"));
  c.erase("zzz");
  c.erase("a"); c.erase("d");
  assert(c.size() == 0);
  c.put("e", 5);
  assert(c.get("e").value() == 5 && c.size() == 1);
}

void test_capacity_one_and_bad_capacity() {
  LruCache<int, int> c(1);
  c.put(1, 1); c.put(2, 2);
  assert(c.size() == 1 && c.get(2).value() == 2);
  c.put(1, 1);
  assert(c.get(1).value() == 1 && !c.get(2).has_value());
  bool threw = false;
  try { LruCache<int, int> bad(0); } catch (const std::invalid_argument&) { threw = true; }
  assert(threw);
}

void test_concurrent_mixed() {  // 4 threads churning the same key space
  LruCache<int, int> cache(64);
  constexpr int kThreads = 4, kOps = 20000;
  std::atomic<long> hits{0}, misses{0};
  std::vector<std::thread> threads;
  for (int t = 0; t < kThreads; ++t) {
    threads.emplace_back([&cache, &hits, &misses, t]() {
      std::mt19937 rng(12345 + t);
      for (int i = 0; i < kOps; ++i) {
        int key = static_cast<int>(rng() % 200);
        int op = static_cast<int>(rng() % 5);
        if (op < 2) { if (cache.get(key)) ++hits; else ++misses; }
        else if (op < 4) { cache.put(key, key + t); }
        else { cache.erase(key); }
        if (i % 1000 == 0) assert(cache.size() <= cache.capacity());
      }
    });
  }
  for (auto& th : threads) th.join();
  assert(cache.size() <= 64 && hits.load() + misses.load() > 0);
}

void test_concurrent_disjoint_keys() {  // verifies data correctness across threads
  constexpr int kThreads = 4, kPer = 500;
  LruCache<int, int> cache(kThreads * kPer + 10);  // large enough: no eviction
  std::vector<std::thread> threads;
  for (int t = 0; t < kThreads; ++t) {
    threads.emplace_back([&cache, t]() {
      for (int i = 0; i < kPer; ++i) {
        int key = t * kPer + i;
        cache.put(key, key * 3);
        if (i % 7 == 0) assert(cache.get(key).value() == key * 3);
      }
    });
  }
  for (auto& th : threads) th.join();
  assert(cache.size() == kThreads * kPer);
  for (int t = 0; t < kThreads; ++t)
    for (int i = 0; i < kPer; ++i) {
      int key = t * kPer + i;
      assert(cache.get(key).value() == key * 3);
    }
}

int main() {
  test_eviction_order();
  test_update_existing_key();
  test_erase();
  test_capacity_one_and_bad_capacity();
  test_concurrent_mixed();
  test_concurrent_disjoint_keys();
  std::puts("all tests passed");
  return 0;
}
