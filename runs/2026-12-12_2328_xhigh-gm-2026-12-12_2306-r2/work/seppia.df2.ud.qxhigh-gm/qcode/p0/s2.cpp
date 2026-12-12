// Thread-safe fixed-capacity LRU cache with unit tests (C++17).
// Build: g++ -std=c++17 -O2 -pthread lru_cache.cpp && ./a.out   (no -DNDEBUG)
// list_.front() is the most recently used entry, list_.back() is the next
// eviction candidate; index_ maps key -> list_ node so get/put/erase are O(1).
#include <atomic>
#include <cassert>
#include <cstddef>
#include <cstdio>
#include <list>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>

template <typename Key, typename Value>
class LruCache {
 public:
  using Size = std::size_t;
  explicit LruCache(Size capacity) : capacity_(capacity) {}

  // Fetch key, promoting it to most-recently-used; false when key is absent.
  bool get(const Key& key, Value& out) {
    std::lock_guard<std::mutex> lock(mu_);
    auto it = index_.find(key);
    if (it == index_.end()) { ++misses_; return false; }
    list_.splice(list_.begin(), list_, it->second);  // move node to front
    out = it->second->second;
    ++hits_;
    return true;
  }

  // Insert or overwrite key; overwriting refreshes recency. Evicts as needed.
  void put(const Key& key, Value value) {
    if (capacity_ == 0) return;  // degenerate cache keeps nothing
    std::lock_guard<std::mutex> lock(mu_);
    if (auto it = index_.find(key); it != index_.end()) {
      it->second->second = std::move(value);
      list_.splice(list_.begin(), list_, it->second);
      return;
    }
    list_.emplace_front(key, std::move(value));
    index_.emplace(key, list_.begin());
    while (list_.size() > capacity_) {  // also handles capacity_ == 1
      index_.erase(list_.back().first);
      list_.pop_back();
      ++evictions_;
    }
  }

  // Drop key; true when the key was present.
  bool erase(const Key& key) {
    std::lock_guard<std::mutex> lock(mu_);
    auto it = index_.find(key);
    if (it == index_.end()) return false;
    list_.erase(it->second);
    index_.erase(it);
    return true;
  }

  void clear() {
    std::lock_guard<std::mutex> lock(mu_);
    list_.clear();
    index_.clear();
  }

  Size size() const { std::lock_guard<std::mutex> l(mu_); return list_.size(); }
  Size evictions() const { std::lock_guard<std::mutex> l(mu_); return evictions_; }
  // Total completed get() calls (hits + misses); used by the tests below.
  Size lookups() const { std::lock_guard<std::mutex> l(mu_); return hits_ + misses_; }

  bool coherent() const {  // test hook: both containers must agree
    std::lock_guard<std::mutex> lock(mu_);
    if (index_.size() != list_.size()) return false;
    for (const auto& e : list_) {
      auto it = index_.find(e.first);
      if (it == index_.end() || it->second->second != e.second) return false;
    }
    return true;
  }

 private:
  using Entry = std::pair<Key, Value>;
  using List = std::list<Entry>;
  Size capacity_;
  List list_;  // front == MRU, back == next to evict
  std::unordered_map<Key, typename List::iterator> index_;
  mutable std::mutex mu_;
  Size hits_ = 0, misses_ = 0, evictions_ = 0;
};

namespace {

// Eviction order for capacity 3; comments show the order MRU..LRU.
void test_eviction_order() {
  LruCache<int, std::string> c(3);
  c.put(1, "one");
  c.put(2, "two");
  c.put(3, "three");  // [3,2,1]
  std::string v;
  assert(c.get(1, v) && v == "one");  // [1,3,2]
  c.put(4, "four");  // evicts 2 -> [4,1,3]
  assert(c.size() == 3 && c.evictions() == 1);
  assert(!c.get(2, v));  // absent lookups never reorder
  assert(c.get(3, v) && v == "three");
  assert(c.get(1, v) && v == "one");
  assert(c.get(4, v) && v == "four");  // [4,1,3]
  c.put(5, "five");  // evicts 3 -> [5,4,1]
  assert(c.evictions() == 2 && !c.get(3, v));
  assert(c.get(1, v) && c.get(4, v) && c.get(5, v));
  assert(c.size() == 3 && c.coherent());
  int x = 0;
  LruCache<int, int> one(1);  // capacity 1: each insert evicts the previous
  one.put(1, 10);
  one.put(2, 20);
  assert(one.size() == 1 && !one.get(1, x) && one.get(2, x) && x == 20);
  LruCache<int, int> zero(0);  // capacity 0 retains nothing
  zero.put(7, 7);
  assert(zero.size() == 0 && !zero.get(7, x));
}

void test_update_existing_key() {
  LruCache<int, int> c(2);
  c.put(1, 10);
  c.put(2, 20);  // [2,1]
  c.put(1, 11);  // in-place update: no growth, 1 refreshes -> [1,2]
  int v = 0;
  assert(c.size() == 2 && c.evictions() == 0);
  assert(c.get(2, v) && v == 20);  // read oldest first ...
  assert(c.get(1, v) && v == 11);  // ... so 2 is now the least recently used
  c.put(3, 30);  // evicts 2, not the just-updated 1
  assert(c.size() == 2 && c.evictions() == 1);
  assert(!c.get(2, v) && c.get(1, v) && v == 11 && c.get(3, v) && v == 30);
  assert(c.coherent());
}

void test_erase() {
  LruCache<std::string, int> c(4);
  c.put("a", 1);
  c.put("b", 2);
  c.put("c", 3);  // [c,b,a]
  int v = 0;
  assert(c.get("a", v) && v == 1);  // [a,c,b]
  assert(c.erase("b") && c.size() == 2);  // [a,c]
  assert(!c.erase("b") && !c.erase("zz"));
  assert(!c.get("b", v));
  assert(c.get("a", v) && c.get("c", v));
  assert(c.erase("a") && c.size() == 1);  // [c]
  c.put("d", 4);  // [d,c]
  assert(!c.get("a", v) && c.get("c", v) && c.get("d", v));
  c.clear();
  assert(c.size() == 0 && !c.get("c", v) && c.coherent());
}

// Four threads hammer one shared cache with put/get/erase and size queries.
void test_concurrent_access() {
  constexpr int kThreads = 4, kOps = 20000, kKeys = 256;
  constexpr std::size_t kCap = 64;
  LruCache<int, int> c(kCap);
  std::atomic<long long> done{0};
  std::thread pool[kThreads];
  for (int t = 0; t < kThreads; ++t) {
    pool[t] = std::thread{[&c, &done, t, kOps, kKeys, kCap] {
      int v = 0;
      for (int i = 0; i < kOps; ++i) {
        int key = (t * 61 + i) % kKeys;
        switch (i % 4) {
          case 0: c.put(key, i); break;
          case 1: c.get(key, v); break;
          case 2: c.erase(key); break;
          default: assert(c.size() <= kCap && c.coherent()); break;
        }
        done.fetch_add(1, std::memory_order_relaxed);
      }
    }};
  }
  for (std::thread& th : pool) th.join();
  assert(done.load() == static_cast<long long>(kThreads) * kOps);
  assert(c.size() <= kCap && c.coherent());
  const std::size_t expected = static_cast<std::size_t>(kThreads) * (kOps / 4);
  assert(c.lookups() == expected);  // every concurrent get() was accounted for
}

}  // namespace

int main() {
  test_eviction_order();
  test_update_existing_key();
  test_erase();
  test_concurrent_access();
  std::puts("all LRU cache tests passed");
  return 0;
}
