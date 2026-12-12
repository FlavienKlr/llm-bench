// Thread-safe LRU cache (C++17) with self-tests. Build: g++ -std=c++17 -pthread
#include <cassert>
#include <cstddef>
#include <iterator>
#include <list>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

template <typename K, typename V>
class LruCache {
 public:
  using Entry = std::pair<K, V>;
  using ListIt = typename std::list<Entry>::iterator;

  explicit LruCache(std::size_t capacity) : capacity_(capacity) {}

  LruCache(const LruCache&) = delete;
  LruCache& operator=(const LruCache&) = delete;

  // Copies the value out and refreshes recency; nullopt when absent.
  std::optional<V> get(const K& key) {
    std::lock_guard<std::mutex> lock(mu_);
    auto it = map_.find(key);
    if (it == map_.end()) return std::nullopt;
    order_.splice(order_.begin(), order_, it->second);  // mark most recently used
    return it->second->second;
  }

  bool contains(const K& key) const {
    std::lock_guard<std::mutex> lock(mu_);
    return map_.find(key) != map_.end();
  }

  // Inserts or updates; evicts least-recently-used entries as needed.
  void put(const K& key, const V& value) {
    std::lock_guard<std::mutex> lock(mu_);
    if (auto it = map_.find(key); it != map_.end()) {
      it->second->second = value;
      order_.splice(order_.begin(), order_, it->second);
      return;
    }
    if (capacity_ == 0) return;  // zero capacity stores nothing
    while (map_.size() >= capacity_) evictLru();
    order_.push_front(Entry(key, value));
    map_.emplace(key, order_.begin());
  }

  // True if the key was present and removed.
  bool erase(const K& key) {
    std::lock_guard<std::mutex> lock(mu_);
    auto it = map_.find(key);
    if (it == map_.end()) return false;
    order_.erase(it->second);
    map_.erase(it);
    return true;
  }

  std::size_t size() const {
    std::lock_guard<std::mutex> lock(mu_);
    return map_.size();
  }

  std::size_t capacity() const { return capacity_; }

  // Diagnostic snapshot: keys ordered most-recent -> least-recent.
  std::vector<K> keysMostRecentFirst() const {
    std::lock_guard<std::mutex> lock(mu_);
    std::vector<K> out;
    out.reserve(order_.size());
    for (const Entry& e : order_) out.push_back(e.first);
    return out;
  }

 private:
  void evictLru() {  // caller holds mu_; capacity_ > 0 and map_ non-empty
    auto last = std::prev(order_.end());
    map_.erase(last->first);
    order_.pop_back();
  }

  mutable std::mutex mu_;
  std::list<Entry> order_;           // front == most recently used
  std::unordered_map<K, ListIt> map_;
  std::size_t capacity_;
};

static void testEvictionOrder() {
  LruCache<int, std::string> c(3);
  c.put(1, "one"); c.put(2, "two"); c.put(3, "three");
  assert(c.size() == 3);
  (void)c.get(1);                     // 1 becomes MRU, so 2 is now the LRU
  c.put(4, "four");                   // must evict 2, not 1 or 3
  assert(!c.contains(2) && c.contains(1) && c.contains(3) && c.contains(4));
  assert(c.keysMostRecentFirst() == std::vector<int>({4, 1, 3}));
  c.put(5, "five");                   // evicts 3
  assert(!c.contains(3) && c.contains(1) && c.contains(4) && c.contains(5));
  assert(*c.get(1) == "one");
  assert(c.keysMostRecentFirst() == std::vector<int>({1, 5, 4}));
}

static void testUpdateExistingKey() {
  LruCache<int, int> c(2);
  c.put(1, 10); c.put(2, 20);
  c.put(1, 11);                       // update: no growth, no eviction
  assert(c.size() == 2);
  assert(*c.get(1) == 11);
  c.put(3, 30);                       // evicts 2, because 1 was refreshed
  assert(!c.contains(2) && c.contains(1) && c.contains(3));
  assert(c.size() == 2 && c.keysMostRecentFirst() == std::vector<int>({3, 1}));
}

static void testErase() {
  LruCache<int, int> c(3);
  c.put(1, 1); c.put(2, 2); c.put(3, 3);
  assert(c.erase(2));
  assert(!c.erase(2));                // missing key -> false
  assert(c.size() == 2 && !c.contains(2) && c.get(2) == std::nullopt);
  c.put(4, 4);                        // room exists, nothing evicted
  assert(c.size() == 3 && c.contains(1) && c.contains(3) && c.contains(4));
  assert(c.keysMostRecentFirst() == std::vector<int>({4, 3, 1}));
}

static void testEdgeCases() {
  LruCache<int, int> empty(3);
  assert(empty.size() == 0 && empty.get(42) == std::nullopt);
  LruCache<int, int> zero(0);
  zero.put(1, 1);
  assert(zero.size() == 0 && !zero.get(1).has_value());
  LruCache<int, int> one(1);
  one.put(1, 1); one.put(2, 2);
  assert(one.size() == 1 && *one.get(2) == 2 && !one.contains(1));
}

static void testConcurrentAccess() {
  constexpr int kThreads = 4, kIters = 5000, kKeys = 64;
  LruCache<int, int> cache(8);        // far smaller than the working set
  std::vector<std::thread> workers;
  workers.reserve(kThreads);
  for (int t = 0; t < kThreads; ++t) {
    workers.emplace_back([&cache, t] {
      for (int i = 0; i < kIters; ++i) {
        const int key = (t * 7 + i * 13) % kKeys;
        switch (i % 3) {
          case 0: cache.put(key, key * t + i); break;
          case 1: (void)cache.get(key); break;
          default: (void)cache.erase(key); break;
        }
      }
    });
  }
  for (auto& w : workers) w.join();

  assert(cache.size() <= cache.capacity());
  const auto keys = cache.keysMostRecentFirst();
  assert(keys.size() == cache.size());
  const std::unordered_set<int> uniq(keys.begin(), keys.end());
  assert(uniq.size() == keys.size());  // no duplicate keys in the order list
}

int main() {
  testEvictionOrder();
  testUpdateExistingKey();
  testErase();
  testEdgeCases();
  testConcurrentAccess();
  return 0;
}
