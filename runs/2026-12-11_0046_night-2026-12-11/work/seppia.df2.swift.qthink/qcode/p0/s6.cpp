// Thread-safe LRU cache (C++17) with unit tests. Build: g++ -std=c++17 -pthread
#include <algorithm>
#include <atomic>
#include <cassert>
#include <cstdio>
#include <list>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename K, typename V>
class LRUCache {
 public:
  using Item = std::pair<K, V>;
  using ListIter = typename std::list<Item>::iterator;

  explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

  // Hit: writes the value into `out` and marks the key most-recently-used.
  bool get(const K& key, V& out) {
    std::lock_guard<std::mutex> lk(mtx_);
    auto it = map_.find(key);
    if (it == map_.end()) return false;
    list_.splice(list_.begin(), list_, it->second);
    out = it->second->second;
    return true;
  }

  // Insert or update; evicts least-recently-used entries beyond capacity.
  void put(const K& key, const V& value) {
    if (capacity_ == 0) return;
    std::lock_guard<std::mutex> lk(mtx_);
    auto it = map_.find(key);
    if (it != map_.end()) {
      it->second->second = value;
      list_.splice(list_.begin(), list_, it->second);
      return;
    }
    list_.emplace_front(key, value);
    map_.emplace(key, list_.begin());
    while (list_.size() > capacity_) {
      map_.erase(list_.back().first);
      list_.pop_back();
    }
  }

  bool erase(const K& key) {
    std::lock_guard<std::mutex> lk(mtx_);
    auto it = map_.find(key);
    if (it == map_.end()) return false;
    list_.erase(it->second);
    map_.erase(it);
    return true;
  }

  std::size_t size() const {
    std::lock_guard<std::mutex> lk(mtx_);
    return list_.size();
  }
  std::size_t capacity() const { return capacity_; }

  // Keys ordered least-recently-used -> most-recently-used (tests / debugging).
  std::vector<K> usageOrder() const {
    std::lock_guard<std::mutex> lk(mtx_);
    std::vector<K> out;
    out.reserve(list_.size());
    for (const Item& item : list_) out.push_back(item.first);
    std::reverse(out.begin(), out.end());
    return out;
  }

 private:
  mutable std::mutex mtx_;
  std::size_t capacity_;
  std::list<Item> list_;  // front == most recently used
  std::unordered_map<K, ListIter> map_;
};

void testBasicPutGetMiss() {
  LRUCache<int, std::string> c(2);
  std::string v = "sentinel";
  assert(!c.get(42, v));
  assert(v == "sentinel");
  c.put(1, "one");
  assert(c.get(1, v) && v == "one");
  assert(c.size() == 1 && c.capacity() == 2);
  c.put(2, "two");
  c.put(3, "three");  // capacity 1 exceeded -> key 1 evicted
  assert(c.size() == 2 && !c.get(1, v));
  assert(c.get(2, v) && v == "two");
}

void testEvictionOrder() {
  LRUCache<int, std::string> c(3);
  c.put(1, "a"); c.put(2, "b"); c.put(3, "c");
  assert(c.usageOrder() == std::vector<int>({1, 2, 3}));
  std::string v;
  assert(c.get(1, v) && v == "a");           // 1 becomes MRU
  assert(c.usageOrder() == std::vector<int>({2, 3, 1}));
  c.put(4, "d");                             // evicts LRU key 2
  assert(c.usageOrder() == std::vector<int>({3, 1, 4}));
  assert(!c.get(2, v));
  assert(c.size() == 3);
  assert(c.get(3, v) && v == "c");
  assert(c.get(4, v) && v == "d");
}

void testUpdateExistingKey() {
  LRUCache<int, int> c(2);
  c.put(1, 10); c.put(2, 20);
  c.put(1, 11);                              // update, no size growth
  assert(c.size() == 2);
  int v = 0;
  assert(c.get(1, v) && v == 11);
  assert(c.usageOrder() == std::vector<int>({2, 1}));
  c.put(3, 30);                              // 2 is now LRU -> evicted
  assert(!c.get(2, v));
  assert(c.get(1, v) && v == 11);
  assert(c.get(3, v) && v == 30);
  assert(c.usageOrder() == std::vector<int>({1, 3}));
}

void testErase() {
  LRUCache<int, int> c(3);
  c.put(1, 1); c.put(2, 2); c.put(3, 3);
  int v = 0;
  assert(c.erase(2));
  assert(!c.erase(2));
  assert(!c.erase(99));
  assert(c.size() == 2);
  assert(!c.get(2, v));
  assert(c.get(1, v) && v == 1);
  c.put(4, 4);                               // order 1,3 -> 1 evicted
  assert(!c.get(1, v));
  assert(c.usageOrder() == std::vector<int>({3, 4}));
}

void testConcurrentAccess() {
  constexpr int kThreads = 4, kPerThread = 2000;
  LRUCache<int, int> cache(64);
  std::atomic<int> hits{0};
  std::vector<std::thread> threads;
  for (int t = 0; t < kThreads; ++t) {
    threads.emplace_back([&cache, &hits, t]() {
      for (int i = 0; i < kPerThread; ++i) {
        const int key = t * kPerThread + i;  // key ranges are disjoint
        cache.put(key, key * 100 + t);
        int v = -1;
        assert(cache.get(key, v));           // just written => still present
        assert(v == key * 100 + t);
        hits.fetch_add(1);
        if (i > 0 && i % 7 == 0) assert(cache.erase(key - 1));
      }
    });
  }
  for (std::thread& th : threads) th.join();
  assert(cache.size() <= cache.capacity());
  assert(hits.load() == kThreads * kPerThread);
}

int main() {
  testBasicPutGetMiss();
  testEvictionOrder();
  testUpdateExistingKey();
  testErase();
  testConcurrentAccess();
  std::puts("all tests passed");
  return 0;
}
