#include <atomic>
#include <cassert>
#include <cstddef>
#include <cstdio>
#include <list>
#include <mutex>
#include <shared_mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Thread-safe fixed-capacity LRU cache: a std::list keeps items in recency order
// (front == most recently used) and a hash map points at its list nodes.
template <typename K, typename V>
class LruCache {
 public:
  explicit LruCache(std::size_t capacity) : capacity_(capacity) {}
  LruCache(const LruCache&) = delete;
  LruCache& operator=(const LruCache&) = delete;

  // Returns false on miss; on hit stores the value and refreshes recency.
  bool get(const K& key, V& out) {
    std::unique_lock<std::shared_mutex> lk(mx_);
    auto it = map_.find(key);
    if (it == map_.end()) { ++misses_; return false; }
    ++hits_;
    items_.splice(items_.begin(), items_, it->second);
    out = it->second->second;
    return true;
  }

  // Inserts or updates key, then evicts least-recently-used items.
  void put(const K& key, const V& value) {
    std::unique_lock<std::shared_mutex> lk(mx_);
    if (auto it = map_.find(key); it != map_.end()) {
      it->second->second = value;
      items_.splice(items_.begin(), items_, it->second);
      return;
    }
    if (capacity_ == 0) return;
    while (items_.size() >= capacity_) {
      map_.erase(items_.back().first);
      items_.pop_back();
    }
    items_.emplace_front(key, value);
    map_.emplace(key, items_.begin());
  }

  bool erase(const K& key) {
    std::unique_lock<std::shared_mutex> lk(mx_);
    auto it = map_.find(key);
    if (it == map_.end()) return false;
    items_.erase(it->second);
    map_.erase(it);
    return true;
  }

  std::size_t size() const {
    std::shared_lock<std::shared_mutex> lk(mx_);
    return items_.size();
  }

  std::size_t capacity() const noexcept { return capacity_; }
  std::size_t hits() const noexcept { return hits_.load(std::memory_order_relaxed); }
  std::size_t misses() const noexcept { return misses_.load(std::memory_order_relaxed); }

  // Keys ordered least- to most-recently used (deterministic test helper).
  std::vector<K> keysLRUOrder() const {
    std::shared_lock<std::shared_mutex> lk(mx_);
    std::vector<K> out;
    out.reserve(items_.size());
    for (auto it = items_.rbegin(); it != items_.rend(); ++it) out.push_back(it->first);
    return out;
  }

 private:
  mutable std::shared_mutex mx_;
  std::list<std::pair<K, V>> items_;  // front == most recently used
  std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
  std::size_t capacity_;
  std::atomic<std::size_t> hits_{0};
  std::atomic<std::size_t> misses_{0};
};

namespace {

void testUpdateExistingKey() {
  LruCache<std::string, int> c(3);
  int v = 0;
  assert(!c.get("a", v) && c.size() == 0);   // a miss must not insert
  c.put("a", 1);
  assert(c.get("a", v) && v == 1);
  c.put("a", 42);                            // update in place, no growth
  assert(c.get("a", v) && v == 42);
  assert(c.size() == 1 && c.capacity() == 3);
  assert(c.hits() == 2 && c.misses() == 1);
}

void testEvictionOrder() {
  LruCache<int, int> c(3);
  int v = 0;
  c.put(1, 10); c.put(2, 20); c.put(3, 30);
  assert(c.keysLRUOrder() == std::vector<int>({1, 2, 3}));
  assert(c.get(1, v));                       // 1 becomes MRU, so 2 is now LRU
  c.put(4, 40);                             // evicts 2
  assert(!c.get(2, v) && c.size() == 3);
  assert(c.get(1, v) && v == 10);
  assert(c.get(3, v) && v == 30);
  assert(c.get(4, v) && v == 40);
  c.put(5, 50);                             // evicts 3
  assert(c.keysLRUOrder() == std::vector<int>({1, 4, 5}));
  assert(!c.get(3, v) && !c.get(2, v) && c.size() == 3);
  LruCache<int, int> zero(0);               // zero capacity stores nothing
  zero.put(9, 9);
  assert(zero.size() == 0 && !zero.get(9, v));
}

void testErase() {
  LruCache<int, std::string> c(2);
  int v = 0;
  c.put(1, "one"); c.put(2, "two");
  assert(c.erase(2) && !c.get(2, v) && c.size() == 1);
  assert(!c.erase(2) && !c.erase(99));      // repeat / unknown erase miss
  c.put(3, "three"); c.put(4, "four");      // 1 is now the LRU victim
  assert(!c.get(1, v) && c.size() == 2);
  c.erase(3);
  c.put(3, "THREE");                        // re-inserting an erased key works
  std::string s;
  assert(c.get(3, s) && s == "THREE" && c.size() == 2);
}

void testConcurrentStress() {
  const std::size_t kThreads = 4, kIters = 20000;
  LruCache<int, int> c(50);
  std::vector<std::thread> pool;
  pool.reserve(kThreads);
  for (std::size_t t = 0; t < kThreads; ++t) {
    pool.emplace_back([&c, t, kIters] {
      int v = -1;
      for (std::size_t i = 0; i < kIters; ++i) {
        c.put(static_cast<int>(t) * 1000 + static_cast<int>(i % 500), static_cast<int>(i));
        if (c.get(static_cast<int>(i % 7), v)) assert(v >= 0);
        if (i % 64 == 0) c.erase(static_cast<int>(i % 50));
        assert(c.size() <= c.capacity());
      }
    });
  }
  for (auto& th : pool) th.join();
  assert(c.size() <= c.capacity());
  assert(c.hits() + c.misses() == kThreads * kIters);
}

void testConcurrentReadsStayConsistent() {
  LruCache<int, int> c(2000);
  for (int i = 0; i < 1000; ++i) c.put(i, i * 3);  // resident; reads never evict
  std::atomic<int> ok{0};
  std::vector<std::thread> pool;
  for (int t = 0; t < 4; ++t) {
    pool.emplace_back([&c, &ok, t] {
      int v = 0;
      for (int i = 0; i < 5000; ++i) {
        const int key = (i * 7 + t) % 1000;
        if (c.get(key, v) && v == key * 3) ++ok;
      }
    });
  }
  for (auto& th : pool) th.join();
  assert(ok.load() == 20000 && c.size() == 1000);
}

}  // namespace

int main() {
  testUpdateExistingKey();
  testEvictionOrder();
  testErase();
  testConcurrentStress();
  testConcurrentReadsStayConsistent();
  std::puts("all LRU cache tests passed");
  return 0;
}
