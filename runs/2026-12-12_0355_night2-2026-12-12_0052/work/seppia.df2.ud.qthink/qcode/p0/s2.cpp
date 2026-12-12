// Thread-safe LRU cache (C++17) with plain-assert unit tests.
// Build & run: g++ -std=c++17 -pthread -O2 lru_cache.cpp && ./a.out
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

// LruCache maps keys to values while tracking recency: entries_.front() is the
// most recently used entry, entries_.back() is the first eviction candidate.
// Every public operation takes the mutex, so calls may come from any thread.
template <typename Key, typename Value>
class LruCache {
 public:
  using List = std::list<std::pair<Key, Value>>;

  explicit LruCache(std::size_t capacity) : capacity_(capacity) {
    assert(capacity != 0 && "LRU capacity must be positive");
  }
  LruCache(const LruCache&) = delete;
  LruCache& operator=(const LruCache&) = delete;

  // Returns the value and marks `key` most recently used; empty on a miss.
  std::optional<Value> get(const Key& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = map_.find(key);
    if (it == map_.end()) return std::nullopt;
    entries_.splice(entries_.begin(), entries_, it->second);  // O(1) recency bump
    return it->second->second;
  }

  // Inserts or overwrites `key`, evicting least recently used entries as needed.
  void put(Key key, Value value) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (auto hit = map_.find(key); hit != map_.end()) {      // update in place
      hit->second->second = std::move(value);
      entries_.splice(entries_.begin(), entries_, hit->second);
      return;
    }
    if (entries_.size() + 1 > capacity_) evictOldest();
    entries_.emplace_front(std::move(key), std::move(value));
    map_.emplace(entries_.front().first, entries_.begin());  // `key` was moved
  }

  // Removes `key` from both containers; true when it was present.
  bool erase(const Key& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = map_.find(key);
    if (it == map_.end()) return false;
    entries_.erase(it->second);
    map_.erase(it);
    return true;
  }

  bool contains(const Key& key) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return map_.find(key) != map_.end();
  }
  std::size_t size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return map_.size();
  }
  bool empty() const { return size() == 0; }
  std::size_t capacity() const noexcept { return capacity_; }

  // Keys evicted since the previous call, oldest first (metrics / tests).
  std::vector<Key> takeEvicted() {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<Key> out;
    out.swap(evicted_);
    return out;
  }

  // Cross-checks the map/list invariants; used by the tests below.
  bool consistent() const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (map_.size() != entries_.size() || entries_.size() > capacity_) return false;
    for (const auto& kv : map_) if (kv.second->first != kv.first) return false;
    for (auto it = entries_.begin(); it != entries_.end(); ++it) {
      auto owner = map_.find(it->first);
      if (owner == map_.end() || owner->second != it) return false;
    }
    return true;
  }

 private:
  // Precondition: entries_ is non-empty, since size_ >= capacity_ >= 1.
  void evictOldest() {
    evicted_.push_back(entries_.back().first);
    map_.erase(entries_.back().first);
    entries_.pop_back();
  }

  mutable std::mutex mutex_;
  const std::size_t capacity_;
  List entries_;
  std::unordered_map<Key, typename List::iterator> map_;
  std::vector<Key> evicted_;
};

static void testPutGetAndMiss() {
  LruCache<int, std::string> c(2);
  assert(c.empty() && c.size() == 0 && c.capacity() == 2);
  c.put(1, "one"); c.put(2, "two");
  assert(c.get(1) == std::string("one") && c.get(2) == std::string("two"));
  assert(!c.get(3).has_value());             // a miss yields an empty optional
  assert(c.size() == 2 && c.consistent());
  LruCache<int, int> single(1);              // capacity 1: every insert evicts
  single.put(1, 1); single.put(2, 2);
  single.put(2, 3);                          // updating the only slot evicts nothing
  assert(single.size() == 1 && !single.contains(1) && single.get(2) == 3);
}

static void testEvictionOrder() {
  LruCache<int, int> c(3);
  c.put(1, 1); c.put(2, 2); c.put(3, 3);     // front->back: 3,2,1 (1 is the LRU)
  assert(c.get(1).has_value());              // 1 becomes MRU, so 2 is the LRU
  c.put(4, 4);                               // evicts 2
  assert(!c.contains(2) && c.get(3).has_value() && c.get(4).has_value());
  auto evicted = c.takeEvicted();
  assert(evicted.size() == 1 && evicted[0] == 2);
  assert(c.takeEvicted().empty());           // the log drains exactly once
  assert(c.size() == 3 && c.consistent());
}

static void testUpdateExistingKey() {
  LruCache<std::string, int> c(2);
  c.put("a", 1); c.put("b", 2);
  c.put("a", 10);                            // update: no growth, "a" is the MRU
  assert(c.size() == 2 && c.takeEvicted().empty() && c.consistent());
  c.put("c", 3);                             // evicts "b", not the freshly set "a"
  assert(!c.contains("b") && *c.get("a") == 10 && *c.get("c") == 3);
  c.put("a", 11);
  assert(*c.get("a") == 11 && c.size() == 2 && c.consistent());
  auto evicted = c.takeEvicted();
  assert(evicted.size() == 1 && evicted[0] == std::string("b"));
}

static void testErase() {
  LruCache<int, int> c(2);
  c.put(1, 1); c.put(2, 2);
  assert(c.erase(2) && !c.erase(2));         // present once, then reported gone
  assert(!c.contains(2) && c.get(1).has_value() && c.size() == 1);
  c.put(3, 3);                               // [3, 1] -- the cache is full again
  c.put(4, 4);                               // evicts 1, the LRU entry
  assert(!c.contains(1) && c.contains(3) && c.contains(4) && c.consistent());
  assert(c.erase(4) && c.erase(3) && !c.erase(1));
  assert(c.empty() && c.consistent());
  auto evicted = c.takeEvicted();
  assert(evicted.size() == 1 && evicted[0] == 1);
}

// Four threads hammer one shared cache with random keys and mixed operations.
// Per-key results are verified single-threaded afterwards: concurrent eviction
// can legitimately drop a key between two calls made by the same thread.
static void testConcurrentAccess(int threads = 4, int perThread = 500) {
  const std::size_t cap = 64;
  LruCache<int, std::string> c(cap);
  std::vector<std::thread> pool;
  for (int t = 0; t < threads; ++t) {
    pool.emplace_back([&c, t, perThread] {
      std::mt19937 rng(1234u + static_cast<unsigned>(t));
      for (int i = 0; i < perThread; ++i) {
        const int key = t * perThread + static_cast<int>(rng() % perThread);
        const unsigned op = rng() % 3;
        if (op == 0) c.put(key, "v" + std::to_string(key));
        else if (op == 1) (void)c.get(key);
        else c.erase(key);
        assert(c.size() <= c.capacity());    // the bound holds at all times
      }
    });
  }
  for (auto& w : pool) w.join();
  assert(c.size() <= cap && c.consistent());
  for (int i = 0; i < 1000; ++i) c.put(i, std::to_string(i));  // deterministic
  assert(c.size() == cap && !c.empty());
  for (int i = 0; i < 1000 - static_cast<int>(cap); ++i) assert(!c.contains(i));
  for (int i = 1000 - static_cast<int>(cap); i < 1000; ++i)
    assert(c.get(i) == std::to_string(i));
}

int main() {
  testPutGetAndMiss();
  testEvictionOrder();
  testUpdateExistingKey();
  testErase();
  testConcurrentAccess();
  std::cout << "All LRU cache tests passed.\n";
  return 0;
}
