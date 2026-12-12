// Thread-safe LRU cache template with unit tests (C++17).
#include <atomic>
#include <cassert>
#include <cstdio>
#include <cstddef>
#include <iterator>
#include <list>
#include <mutex>
#include <optional>
#include <random>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <class K, class V>
class LRUCache {
 public:
  explicit LRUCache(std::size_t capacity) : cap_(capacity) {}

  // Returns false when absent; refreshes recency on hit.
  bool get(const K& key, V& out) {
    std::lock_guard<std::mutex> lk(mu_);
    auto it = map_.find(key);
    if (it == map_.end()) return false;
    items_.splice(items_.begin(), items_, it->second);
    out = it->second->second;
    return true;
  }

  std::optional<V> get(const K& key) {  // requires default-constructible V
    V v{};
    return get(key, v) ? std::optional<V>{v} : std::nullopt;
  }

  void put(const K& key, const V& value) {
    std::lock_guard<std::mutex> lk(mu_);
    insert_(key, value);
  }

  void put(const K& key, V&& value) {
    std::lock_guard<std::mutex> lk(mu_);
    insert_(key, std::move(value));
  }

  bool erase(const K& key) {
    std::lock_guard<std::mutex> lk(mu_);
    auto it = map_.find(key);
    if (it == map_.end()) return false;
    items_.erase(it->second);
    map_.erase(it);
    return true;
  }

  std::size_t size() const {
    std::lock_guard<std::mutex> lk(mu_);
    return map_.size();
  }
  std::size_t capacity() const { return cap_; }

  // Test helpers: keys from most-recently-used to least-recently-used.
  std::vector<K> orderMRUtoLRU() const {
    std::lock_guard<std::mutex> lk(mu_);
    std::vector<K> out;
    out.reserve(items_.size());
    for (const auto& kv : items_) out.push_back(kv.first);
    return out;
  }
  bool consistent() const {
    std::lock_guard<std::mutex> lk(mu_);
    return map_.size() == items_.size();
  }

 private:
  template <class Val>
  void insert_(const K& key, Val&& value) {
    if (cap_ == 0) return;  // zero capacity stores nothing
    auto it = map_.find(key);
    if (it != map_.end()) {  // update existing key + refresh recency
      it->second->second = std::forward<Val>(value);
      items_.splice(items_.begin(), items_, it->second);
      return;
    }
    items_.emplace_front(key, std::forward<Val>(value));  // front == MRU
    map_.emplace(key, items_.begin());
    if (map_.size() > cap_) {  // evict least recently used (back)
      auto lru = std::prev(items_.end());
      map_.erase(lru->first);
      items_.pop_back();
    }
  }

  std::list<std::pair<K, V>> items_;
  std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
  mutable std::mutex mu_;
  std::size_t cap_;
};

static void testPutGet() {
  LRUCache<int, std::string> c(2);
  assert(c.size() == 0 && !c.get(1) && !c.erase(1));
  c.put(1, "one");
  c.put(2, "two");
  assert(c.size() == 2);
  assert(c.get(1) == std::string("one"));
  assert(!c.get(3));
  std::string buf;
  assert(c.get(2, buf) && buf == "two");
  LRUCache<int, int> zero(0);
  zero.put(7, 7);
  assert(zero.size() == 0 && !zero.get(7));
}

static void testUpdateExistingKey() {
  LRUCache<int, int> c(3);
  c.put(1, 10); c.put(2, 20); c.put(3, 30);
  c.put(1, 11);  // overwrite, no growth, becomes MRU
  assert(c.size() == 3);
  assert(c.get(1).value() == 11);
  assert((c.orderMRUtoLRU() == std::vector<int>{1, 3, 2}));
  c.put(2, 22);
  assert(c.size() == 3 && c.get(2).value() == 22);
}

static void testEvictionOrder() {
  LRUCache<int, int> c(3);
  for (int i = 1; i <= 3; ++i) c.put(i, i * 10);
  assert(c.get(1));        // 1 refreshed
  c.put(4, 40);            // evicts key 2 (oldest)
  assert(!c.get(2) && c.size() == 3);
  assert((c.orderMRUtoLRU() == std::vector<int>{4, 1, 3}));
  c.get(3);
  c.put(5, 50);            // evicts key 1 (oldest)
  assert(!c.get(1) && c.get(5).value() == 50);
  assert((c.orderMRUtoLRU() == std::vector<int>{5, 3, 4}));
}

static void testErase() {
  LRUCache<int, int> c(3);
  c.put(1, 1); c.put(2, 2); c.put(3, 3);
  assert(!c.erase(99));
  assert(c.erase(2) && c.size() == 2 && !c.get(2));
  assert((c.orderMRUtoLRU() == std::vector<int>{3, 1}));
  c.put(2, 20);            // reinsert after erase
  assert(c.get(2).value() == 20 && c.size() == 3);
  assert(c.consistent());
}

static void testConcurrent() {
  constexpr std::size_t kCap = 64, kKeys = 100, kIters = 5000;
  LRUCache<int, long> cache(kCap);
  std::atomic<int> done{0};
  std::vector<std::thread> pool;
  for (int t = 0; t < 4; ++t) {
    pool.emplace_back([&, t] {
      std::mt19937 rng(1234u + static_cast<unsigned>(t));
      for (std::size_t i = 0; i < kIters; ++i) {
        switch (i % 3) {
          case 0: cache.put(static_cast<int>(i % kKeys), static_cast<long>(i)); break;
          case 1: (void)cache.get(static_cast<int>(rng() % kKeys)); break;
          default: (void)cache.erase(1000 + static_cast<int>(i % 10)); break;  // never inserted
        }
      }
      done.fetch_add(1);
    });
  }
  for (auto& th : pool) th.join();
  assert(done.load() == 4);
  assert(cache.size() == kCap);            // every key inserted at least once
  assert(cache.size() <= cache.capacity());
  assert(cache.consistent());
  assert(cache.orderMRUtoLRU().size() == cache.size());
  for (int key = 0; key < static_cast<int>(kKeys); ++key) {
    auto v = cache.get(key);
    assert(!v.has_value() || (*v >= 0 && *v < static_cast<long>(kIters)));
  }
}

int main() {
  testPutGet();
  testUpdateExistingKey();
  testEvictionOrder();
  testErase();
  testConcurrent();
  std::puts("all LRU cache tests passed");
  return 0;
}
