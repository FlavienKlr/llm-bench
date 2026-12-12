// Thread-safe LRU cache template (C++17): get / put / erase with capacity eviction.
// Build: g++ -std=c++17 -O2 -pthread lru_cache.cpp -o lru && ./lru
#include <atomic>
#include <cassert>
#include <cstddef>
#include <iostream>
#include <list>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename K, typename V>
class LRUCache {
  using List = std::list<std::pair<K, V>>;  // front == most recently used
  using Map = std::unordered_map<K, typename List::iterator>;

 public:
  explicit LRUCache(std::size_t capacity) : capacity_(capacity) {
    if (capacity == 0) throw std::invalid_argument("LRUCache: capacity must be > 0");
  }
  LRUCache(const LRUCache&) = delete;
  LRUCache& operator=(const LRUCache&) = delete;

  bool get(const K& key, V& out) {  // true + value if present; refreshes recency
    std::lock_guard<std::mutex> lock(mtx_);
    auto it = map_.find(key);
    if (it == map_.end()) return false;
    items_.splice(items_.begin(), items_, it->second);  // promote to MRU in O(1)
    out = it->second->second;
    return true;
  }

  void put(const K& key, const V& value) {  // insert/update; evicts LRU when full
    std::lock_guard<std::mutex> lock(mtx_);
    if (auto it = map_.find(key); it != map_.end()) {
      it->second->second = value;  // in-place update: no eviction needed
      items_.splice(items_.begin(), items_, it->second);
      return;
    }
    if (items_.size() >= capacity_) {  // drop the LRU entry (list back)
      map_.erase(items_.back().first);
      items_.pop_back();
    }
    items_.emplace_front(key, value);
    map_.emplace(key, items_.begin());
  }

  bool erase(const K& key) {  // true if a key was removed
    std::lock_guard<std::mutex> lock(mtx_);
    auto it = map_.find(key);
    if (it == map_.end()) return false;
    items_.erase(it->second);
    map_.erase(it);
    return true;
  }

  std::size_t size() const { std::lock_guard<std::mutex> lock(mtx_); return map_.size(); }
  bool contains(const K& key) const {
    std::lock_guard<std::mutex> lock(mtx_);
    return map_.find(key) != map_.end();
  }

  std::vector<K> keysMRUtoLRU() const {  // MRU first; verifies eviction order
    std::lock_guard<std::mutex> lock(mtx_);
    std::vector<K> keys;
    for (const auto& entry : items_) keys.push_back(entry.first);
    return keys;
  }

  void checkInvariants() const {  // map <-> list agreement and capacity bound
    std::lock_guard<std::mutex> lock(mtx_);
    assert(map_.size() == items_.size() && map_.size() <= capacity_);
    for (const auto& kv : map_) assert((kv.second->first == kv.first));
  }

 private:
  const std::size_t capacity_;
  mutable std::mutex mtx_;
  List items_;
  Map map_;
};

static void testPutGetAndCapacityOne() {
  LRUCache<int, std::string> cache(2);
  std::string v;
  assert(!cache.get(1, v));
  cache.put(1, "one");
  cache.put(2, "two");
  assert(cache.size() == 2 && cache.get(1, v) && v == "one" && !cache.get(3, v));
  LRUCache<int, int> one(1);  int n = 0;
  one.put(1, 1);
  one.put(2, 2);  // a size-1 cache evicts the LRU key as soon as it is full
  assert(one.size() == 1 && one.get(2, n) && n == 2 && !one.contains(1));
  one.put(2, 22);
  assert(one.size() == 1 && one.get(2, n) && n == 22);
  bool threw = false;
  try { LRUCache<int, int> zero(0); } catch (const std::invalid_argument&) { threw = true; }
  assert(threw);
  cache.checkInvariants();
}

static void testUpdateExistingKey() {
  LRUCache<int, int> cache(3);  int v = 0;
  cache.put(1, 10); cache.put(2, 20); cache.put(3, 30);
  assert((cache.keysMRUtoLRU() == std::vector<int>{3, 2, 1}));
  cache.put(2, 22);  // update changes the value, keeps size, promotes to MRU
  assert(cache.size() == 3 && cache.get(2, v) && v == 22);
  cache.put(2, 23); cache.put(2, 24);
  assert(cache.size() == 3 && cache.get(2, v) && v == 24);
  assert((cache.keysMRUtoLRU() == std::vector<int>{2, 3, 1}));
  cache.checkInvariants();
}

static void testEvictionOrder() {
  LRUCache<int, int> cache(3);  int v = 0;
  cache.put(1, 100); cache.put(2, 200); cache.put(3, 300);
  assert(cache.get(1, v) && v == 100);  // 1 becomes MRU: order is 1, 3, 2
  assert((cache.keysMRUtoLRU() == std::vector<int>{1, 3, 2}));
  cache.put(4, 400);  // cache is full: the LRU key 2 is evicted
  assert(!cache.contains(2) && cache.size() == 3);
  assert((cache.keysMRUtoLRU() == std::vector<int>{4, 1, 3}));
  cache.put(5, 500);  // key 3 is now the eviction victim
  assert(!cache.contains(3) && cache.contains(1) && cache.contains(4) && cache.contains(5));
  cache.put(1, 111);  // the update path must never evict a live key
  assert(cache.size() == 3 && cache.get(1, v) && v == 111);
  assert((cache.keysMRUtoLRU() == std::vector<int>{1, 5, 4}));
  cache.checkInvariants();
}

static void testErase() {
  LRUCache<int, int> cache(3);  int v = 0;
  cache.put(1, 1); cache.put(2, 2); cache.put(3, 3);
  assert(cache.erase(2) && !cache.contains(2) && !cache.get(2, v));
  assert(!cache.erase(2));  // erasing an absent key is a no-op
  assert(cache.size() == 2);
  cache.put(4, 4);  // room is free now, so nothing is evicted
  assert((cache.keysMRUtoLRU() == std::vector<int>{4, 3, 1}));
  cache.put(5, 5);  // full again: key 1 is the eviction victim
  assert(!cache.contains(1) && cache.contains(3) && cache.contains(4));
  assert(cache.erase(5) && cache.erase(4) && cache.erase(3));
  assert(cache.size() == 0 && cache.keysMRUtoLRU().empty());
  cache.checkInvariants();
}

static void testConcurrentAccess() {
  constexpr int kThreads = 4, kIters = 20000, kCapacity = 8;
  LRUCache<int, int> cache(kCapacity);
  std::atomic<unsigned long long> reads{0}, writes{0}, erases{0}, faults{0};
  std::vector<std::thread> pool;
  pool.reserve(2 * kThreads);
  // Phase 1: disjoint key ranges, so every get() must hit this thread's value.
  for (int t = 0; t < kThreads; ++t)
    pool.emplace_back([&cache, &reads, &writes, &erases, &faults, t] {
      int v = -1;
      for (int i = 0; i < kIters; ++i) {
        const int key = t * 16 + i % 16;  // thread t owns keys [16t, 16t + 16)
        cache.put(key, key + t);
        writes.fetch_add(1, std::memory_order_relaxed);
        if (!cache.get(key, v) || v != key + t) faults.fetch_add(1, std::memory_order_relaxed);
        else reads.fetch_add(1, std::memory_order_relaxed);
        if (i % 50 == 0 && cache.erase(key)) erases.fetch_add(1, std::memory_order_relaxed);
      }
    });
  for (std::thread& th : pool) th.join();
  const auto total = static_cast<unsigned long long>(kThreads) * kIters;
  assert(faults.load() == 0 && reads.load() == total && writes.load() == total);
  assert(erases.load() > 0);
  assert(cache.size() <= static_cast<std::size_t>(kCapacity));
  cache.checkInvariants();
  pool.clear();
  // Phase 2: one shared key space; every writer stores value == key, so any hit
  // must observe that key even while other threads erase and reinsert it.
  for (int t = 0; t < kThreads; ++t)
    pool.emplace_back([&cache, &faults, &erases] {
      int v = 0;
      for (int i = 0; i < kIters; ++i) {
        const int key = (i * 13 + 7) % 40;
        cache.put(key, key);
        if (cache.get(key, v) && v != key) faults.fetch_add(1, std::memory_order_relaxed);
        if (i % 7 == 0 && cache.erase(key)) erases.fetch_add(1, std::memory_order_relaxed);
      }
    });
  for (std::thread& th : pool) th.join();
  assert(faults.load() == 0 && erases.load() > 0);
  assert(cache.size() <= static_cast<std::size_t>(kCapacity));
  cache.checkInvariants();
}

int main() {
  testPutGetAndCapacityOne();  testUpdateExistingKey();
  testEvictionOrder();  testErase();  testConcurrentAccess();
  std::cout << "all LRU cache tests passed\n";
  return 0;
}
