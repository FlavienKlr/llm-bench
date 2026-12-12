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

// Thread-safe LRU cache. order_ runs [MRU ... LRU]; index_ maps key -> list node.
// Every public method takes the same mutex, so operations are linearizable.
template <typename K, typename V>
class LRUCache {
 public:
  using Node = typename std::list<std::pair<K, V>>::iterator;
  explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}
  LRUCache(const LRUCache&) = delete;
  LRUCache& operator=(const LRUCache&) = delete;

  // Fetch value for key and promote it to MRU; false when key is absent.
  bool get(const K& key, V& out) {
    std::lock_guard<std::mutex> lk(mu_);
    auto it = index_.find(key);
    if (it == index_.end()) return false;
    order_.splice(order_.begin(), order_, it->second);
    out = it->second->second;
    return true;
  }

  bool contains(const K& key) {
    std::lock_guard<std::mutex> lk(mu_);
    return index_.find(key) != index_.end();
  }

  // Insert or overwrite key, then evict least-recently-used entries past capacity_.
  void put(const K& key, const V& value) {
    std::lock_guard<std::mutex> lk(mu_);
    if (auto it = index_.find(key); it != index_.end()) {
      it->second->second = value;
      order_.splice(order_.begin(), order_, it->second);
      return;
    }
    order_.emplace_front(key, value);
    index_.emplace(key, order_.begin());
    while (order_.size() > capacity_) {  // also drains the cache when capacity_ == 0
      index_.erase(order_.back().first);
      order_.pop_back();
    }
  }

  bool erase(const K& key) {
    std::lock_guard<std::mutex> lk(mu_);
    auto it = index_.find(key);
    if (it == index_.end()) return false;
    order_.erase(it->second);
    index_.erase(it);
    return true;
  }

  std::size_t size() const {
    std::lock_guard<std::mutex> lk(mu_);
    return index_.size();
  }

  std::vector<K> keys_mru_to_lru() const {
    std::lock_guard<std::mutex> lk(mu_);
    std::vector<K> keys;
    keys.reserve(order_.size());
    for (const auto& kv : order_) keys.push_back(kv.first);
    return keys;
  }

 private:
  const std::size_t capacity_;
  std::list<std::pair<K, V>> order_;
  std::unordered_map<K, Node> index_;
  mutable std::mutex mu_;
};

static void test_eviction_order() {
  LRUCache<int, int> c(3);
  c.put(1, 10); c.put(2, 20); c.put(3, 30);
  assert(c.size() == 3);
  int v = 0;
  assert(c.get(1, v) && v == 10);            // 1 becomes MRU, so 2 is now LRU
  c.put(4, 40);                               // evicts 2
  assert(!c.contains(2) && c.contains(1) && c.contains(3) && c.contains(4));
  const std::vector<int> expect{4, 3, 1};
  assert(c.keys_mru_to_lru() == expect);
  c.put(5, 50);                               // evicts 1
  assert(!c.contains(1) && c.get(5, v) && v == 50 && c.size() == 3);
  assert(!c.get(42, v));                      // miss on unknown key
  LRUCache<int, int> zero(0);
  zero.put(1, 1);
  assert(zero.size() == 0 && !zero.contains(1));
}

static void test_update_existing_key() {
  LRUCache<std::string, int> c(2);
  c.put("a", 1); c.put("b", 2);
  c.put("a", 11);                             // overwrite: no growth, no eviction
  assert(c.size() == 2 && c.contains("b"));
  int v = 0;
  assert(c.get("a", v) && v == 11);
  assert((c.keys_mru_to_lru() == std::vector<std::string>{"a", "b"}));
  c.put("c", 3);                              // "b" is LRU now
  assert(!c.contains("b") && c.size() == 2);
}

static void test_erase() {
  LRUCache<int, int> c(4);
  for (int i = 0; i < 4; ++i) c.put(i, i * i);
  int v = 0;
  assert(c.erase(2) && !c.erase(2));          // second erase is a miss
  assert(!c.contains(2) && c.size() == 3);
  c.put(9, 81);                               // still room: nothing evicted
  assert(c.size() == 4 && c.get(9, v) && v == 81);
  c.erase(0); c.erase(1); c.erase(3); c.erase(9);
  assert(c.size() == 0 && c.keys_mru_to_lru().empty());
  c.put(7, 49);
  assert(c.get(7, v) && v == 49);
}

static void test_concurrent_access() {
  constexpr std::size_t kCap = 64;
  constexpr int kThreads = 4, kIters = 20000;
  LRUCache<int, int> cache(kCap);
  std::vector<long> hits(kThreads, 0), misses(kThreads, 0);
  std::vector<std::thread> pool;
  pool.reserve(kThreads);
  for (int t = 0; t < kThreads; ++t) {
    pool.emplace_back([&cache, &hits, &misses, t] {
      int v = 0;
      for (int i = 0; i < kIters; ++i) {
        const int key = t * 1000 + i % 50;
        cache.put(key, i);
        if (cache.get(key, v)) ++hits[t]; else ++misses[t];
        if (i % 11 == 0) cache.erase(key + 500);
        if (i % 13 == 0) (void)cache.contains(key);
      }
    });
  }
  for (auto& th : pool) th.join();
  for (int t = 0; t < kThreads; ++t) {
    assert(hits[t] + misses[t] == kIters && hits[t] > 0);
  }
  const auto keys = cache.keys_mru_to_lru();   // no writers remain: state is stable
  assert(keys.size() == cache.size() && keys.size() <= kCap);
  for (std::size_t i = 0; i < keys.size(); ++i) {
    assert(keys[i] >= 0 && keys[i] < kThreads * 1000);
    for (std::size_t j = i + 1; j < keys.size(); ++j) assert(keys[i] != keys[j]);
  }
}

int main() {
  test_eviction_order();
  test_update_existing_key();
  test_erase();
  test_concurrent_access();
  std::cout << "all LRU cache tests passed\n";
  return 0;
}
