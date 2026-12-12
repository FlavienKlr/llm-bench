// Thread-safe LRU cache with get / put / erase and capacity-based eviction.
// Build & run: g++ -std=c++17 -O2 -pthread lru_cache.cpp && ./a.out
#include <cassert>
#include <cstddef>
#include <iostream>
#include <list>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Fixed-capacity key/value store that discards the least recently used entry
// whenever an insert would exceed capacity. Every method holds an internal
// mutex, so one instance can be shared freely by several threads.
template <typename Key, typename Value>
class LruCache {
 public:
  explicit LruCache(std::size_t capacity = 16) : capacity_(capacity) {}

  // Hit: copies the stored value into `out` and refreshes the key's recency.
  bool get(const Key& key, Value& out) {
    std::lock_guard<std::mutex> lock(mu_);
    auto it = index_.find(key);
    if (it == index_.end()) return false;
    lru_.splice(lru_.begin(), lru_, it->second);  // O(1) move-to-front
    out = it->second->second;
    return true;
  }

  // Inserts or updates `key`, then evicts least recently used entries.
  void put(const Key& key, const Value& value) {
    std::lock_guard<std::mutex> lock(mu_);
    if (capacity_ == 0) return;  // a zero-capacity cache stores nothing
    if (auto it = index_.find(key); it != index_.end()) {  // update in place
      it->second->second = value;
      lru_.splice(lru_.begin(), lru_, it->second);
      return;
    }
    lru_.emplace_front(key, value);  // front == most recently used
    index_.emplace(key, lru_.begin());
    while (index_.size() > capacity_) {  // back == least recently used
      index_.erase(lru_.back().first);
      lru_.pop_back();
    }
  }

  // Removes `key`; returns false when the key is absent.
  bool erase(const Key& key) {
    std::lock_guard<std::mutex> lock(mu_);
    auto it = index_.find(key);
    if (it == index_.end()) return false;
    lru_.erase(it->second);
    index_.erase(it);
    return true;
  }

  std::size_t size() const { std::lock_guard<std::mutex> l(mu_); return index_.size(); }
  void clear() { std::lock_guard<std::mutex> l(mu_); lru_.clear(); index_.clear(); }

 private:
  using Node = std::pair<Key, Value>;
  std::size_t capacity_;
  mutable std::mutex mu_;
  std::list<Node> lru_;  // recency order: front = MRU, back = LRU
  std::unordered_map<Key, typename std::list<Node>::iterator> index_;
};

static std::size_t g_checks = 0;
#define CHECK(cond) do { assert(cond); ++g_checks; } while (0)

// Sequential checks: exactly which entry is evicted, and when.
static void testEvictionOrder() {
  LruCache<int, int> c(3);
  c.put(1, 10); c.put(2, 20); c.put(3, 30);  // MRU..LRU: 3, 2, 1
  CHECK(c.size() == 3);
  int v = 0;
  CHECK(c.get(1, v) && v == 10);  // 1 becomes MRU, so 2 turns into the LRU entry
  c.put(4, 40);                   // evicts 2
  CHECK(!c.get(2, v));
  CHECK(c.get(1, v) && v == 10);
  CHECK(c.get(3, v) && v == 30);
  CHECK(c.get(4, v) && v == 40);  // MRU..LRU now: 4, 3, 1
  c.put(5, 50);                   // evicts 1
  CHECK(!c.get(1, v));
  CHECK(c.get(3, v) && v == 30);
  CHECK(c.get(4, v) && v == 40);
  CHECK(c.get(5, v) && v == 50);
  CHECK(c.size() == 3);
}

// Degenerate capacities and non-trivial key/value types.
static void testDegenerateCases() {
  LruCache<int, int> zero(0);
  zero.put(1, 1);  // nothing is kept when capacity is zero
  int v = 0;
  CHECK(zero.size() == 0 && !zero.get(1, v) && !zero.erase(1));
  LruCache<int, int> one(1);  // capacity 1 keeps only the newest entry
  one.put(1, 100); one.put(2, 200);
  CHECK(one.size() == 1 && !one.get(1, v));
  CHECK(one.get(2, v) && v == 200);
  LruCache<std::string, std::string> s(2);
  std::string sv;
  s.put("a", "alpha"); s.put("b", "beta"); s.put("c", "gamma");  // evicts "a"
  CHECK(s.size() == 2 && !s.get("a", sv));
  CHECK(s.get("b", sv) && sv == "beta" && s.get("c", sv) && sv == "gamma");
}

// Updating an existing key must not grow the cache; it refreshes recency.
static void testUpdateExistingKey() {
  LruCache<int, int> c(2);
  c.put(1, 1); c.put(2, 2);
  c.put(1, 11); c.put(1, 111);
  CHECK(c.size() == 2);
  int v = 0;
  CHECK(c.get(1, v) && v == 111);
  CHECK(c.get(2, v) && v == 2);      // MRU..LRU now: 2, 1
  c.put(3, 3);                       // evicts 1
  CHECK(!c.get(1, v) && c.get(2, v) && c.get(3, v));
  CHECK(c.size() == 2);
}

// erase() removes an entry, frees room, and is a no-op for absent keys.
static void testErase() {
  LruCache<int, int> c(3);
  c.put(1, 1); c.put(2, 2); c.put(3, 3);
  int v = 0;
  CHECK(c.erase(2));           // existing key
  CHECK(!c.erase(2));          // absent key
  CHECK(c.size() == 2 && !c.get(2, v));
  CHECK(c.get(1, v) && v == 1 && c.get(3, v) && v == 3);
  c.put(4, 4);                 // reuses the freed slot, nothing evicted
  CHECK(c.size() == 3 && c.get(1, v) && c.get(4, v) && !c.get(2, v));
  CHECK(c.erase(1) && c.erase(3) && c.size() == 1);
  c.clear();
  CHECK(c.size() == 0);
}

// 4 threads over disjoint key ranges; capacity exceeds all keys, so the
// resulting sizes are exactly predictable while the access is concurrent.
static void testConcurrentAccess() {
  constexpr int kThreads = 4, kPerThread = 100;
  LruCache<int, int> cache(kThreads * kPerThread);
  std::vector<std::thread> workers;
  workers.reserve(kThreads);
  for (int t = 0; t < kThreads; ++t)
    workers.emplace_back([&, t] {
      const int base = t * kPerThread;
      for (int i = 0; i < kPerThread; ++i) cache.put(base + i, (base + i) * 7);
      int v = 0;
      for (int i = 0; i < kPerThread; ++i)
        assert(cache.get(base + i, v) && v == (base + i) * 7);
      for (int i = 0; i < kPerThread; i += 2) assert(cache.erase(base + i));
    });
  for (auto& w : workers) w.join();
  CHECK(cache.size() == kThreads * kPerThread / 2);
  workers.clear();  // second wave: each thread drains the keys it kept
  for (int t = 0; t < kThreads; ++t)
    workers.emplace_back([&, t] {
      const int base = t * kPerThread;
      for (int i = 1; i < kPerThread; i += 2) assert(cache.erase(base + i));
    });
  for (auto& w : workers) w.join();
  CHECK(cache.size() == 0);
}

// 4 threads hammer one tiny shared cache: hits/misses are timing dependent,
// but every observed value must be coherent and size() must stay bounded.
static void testConcurrentEviction() {
  constexpr int kThreads = 4, kKeys = 200, kOps = 20000, kCap = 64;
  LruCache<int, int> cache(kCap);
  std::vector<std::thread> workers;
  workers.reserve(kThreads);
  for (int t = 0; t < kThreads; ++t)
    workers.emplace_back([&, t] {
      for (int i = 0; i < kOps; ++i) {
        const int key = (t * 37 + i * 11) % kKeys;
        cache.put(key, key * 7);
        int v = 0;
        if (cache.get(key, v)) assert(v == key * 7);
        assert(cache.size() <= kCap);
        if (i % 17 == 0) cache.erase((key + 1) % kKeys);
      }
    });
  for (auto& w : workers) w.join();
  CHECK(cache.size() > 0 && cache.size() <= kCap);
}

int main() {
  testEvictionOrder();
  testDegenerateCases();
  testUpdateExistingKey();
  testErase();
  testConcurrentAccess();
  testConcurrentEviction();
  std::cout << "All " << g_checks << " LRU cache checks passed.\n";
  return 0;
}
