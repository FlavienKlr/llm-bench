// Thread-safe LRU cache with capacity eviction (C++17).
// Build: g++ -std=c++17 -pthread -Wall -Wextra -o lru lru_cache.cpp && ./lru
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

namespace {

// order_ keeps entries in recency order (front = most recently used) while
// index_ maps keys to list iterators, so get/put/erase are all O(1).
// A single mutex guards every public member, so all calls are thread-safe.
template <typename K, typename V>
class LruCache {
 public:
  // capacity is clamped to at least 1.
  explicit LruCache(std::size_t capacity) : cap_(capacity ? capacity : 1) {}

  LruCache(const LruCache&) = delete;
  LruCache& operator=(const LruCache&) = delete;

  // Copies the stored value into out; returns true if the key was present.
  bool get(const K& key, V& out) {
    std::lock_guard<std::mutex> lock(mu_);
    auto it = index_.find(key);
    if (it == index_.end()) return false;
    order_.splice(order_.begin(), order_, it->second);  // refresh recency
    out = it->second->second;
    return true;
  }

  bool contains(const K& key) const {
    std::lock_guard<std::mutex> lock(mu_);
    return index_.find(key) != index_.end();
  }

  // Inserts or updates key, evicting the least recently used entry if full.
  void put(const K& key, const V& value) {
    std::lock_guard<std::mutex> lock(mu_);
    if (auto it = index_.find(key); it != index_.end()) {  // update in place
      it->second->second = value;
      order_.splice(order_.begin(), order_, it->second);
      return;
    }
    if (order_.size() >= cap_) {
      index_.erase(order_.back().first);
      order_.pop_back();
    }
    order_.emplace_front(key, value);
    index_.emplace(key, order_.begin());
  }

  bool erase(const K& key) {
    std::lock_guard<std::mutex> lock(mu_);
    auto it = index_.find(key);
    if (it == index_.end()) return false;
    order_.erase(it->second);
    index_.erase(it);
    return true;
  }

  std::size_t size() const {
    std::lock_guard<std::mutex> lock(mu_);
    return index_.size();
  }

  std::size_t capacity() const { return cap_; }

  // Test helper: snapshot of the keys, least recently used first.
  std::vector<K> keysLruToMru() const {
    std::lock_guard<std::mutex> lock(mu_);
    std::vector<K> keys;
    keys.reserve(index_.size());
    for (auto r = order_.rbegin(); r != order_.rend(); ++r) keys.push_back(r->first);
    return keys;
  }

 private:
  using Entry = std::pair<K, V>;
  using ListIt = typename std::list<Entry>::iterator;
  std::list<Entry> order_;
  std::unordered_map<K, ListIt> index_;
  std::size_t cap_;
  mutable std::mutex mu_;
};

void testEvictionOrder() {
  LruCache<int, std::string> c(3);
  assert(c.capacity() == 3 && c.size() == 0);
  c.put(1, "one");
  c.put(2, "two");
  c.put(3, "three");
  assert(c.size() == 3);
  assert(c.keysLruToMru() == (std::vector<int>{1, 2, 3}));

  std::string v;
  bool hit = c.get(1, v);  // key 1 becomes the most recently used
  assert(hit && v == "one");
  assert(c.keysLruToMru() == (std::vector<int>{2, 3, 1}));

  c.put(4, "four");  // evicts 2, the current LRU key
  assert(!c.contains(2) && c.size() == 3);
  assert(c.keysLruToMru() == (std::vector<int>{3, 1, 4}));

  c.put(3, "THREE");  // update: no growth, recency refreshed
  assert(c.size() == 3 && c.contains(3));
  hit = c.get(3, v);
  assert(hit && v == "THREE");
  assert(c.keysLruToMru() == (std::vector<int>{1, 4, 3}));
  c.put(5, "five");  // evicts 1
  assert(c.keysLruToMru() == (std::vector<int>{4, 3, 5}));

  hit = c.get(42, v);
  assert(!hit && v.empty());

  LruCache<int, int> one(1);  // single-slot cache
  one.put(1, 10);
  one.put(2, 20);
  assert(one.size() == 1 && !one.contains(1) && one.contains(2));
}

void testErase() {
  LruCache<std::string, int> c(4);
  c.put("a", 1);
  c.put("b", 2);
  c.put("c", 3);
  assert(!c.erase("missing"));
  assert(c.erase("b") && !c.erase("b"));
  assert(c.size() == 2 && !c.contains("b"));
  assert(c.keysLruToMru() == (std::vector<std::string>{"a", "c"}));

  c.put("a", 11);  // update existing key
  c.put("d", 4);
  assert(c.size() == 3 && c.keysLruToMru() == (std::vector<std::string>{"c", "a", "d"}));

  c.put("b", 22);  // re-insert after erase
  assert(c.contains("b") && c.size() == 4);
  for (int i = 0; i < 20; ++i) c.put("k" + std::to_string(i), i);
  assert(c.size() == c.capacity());
  assert(c.keysLruToMru().size() == c.capacity());
  assert(!c.contains("a") && !c.contains("c"));  // both long since evicted
}

void testConcurrentAccess() {
  constexpr int kThreads = 4, kIters = 20000, kKeys = 300;
  LruCache<int, int> cache(37);  // capacity far below the key space
  std::vector<std::thread> workers;
  workers.reserve(kThreads);
  for (int t = 0; t < kThreads; ++t) {
    workers.emplace_back([&, t] {
      for (int i = 0; i < kIters; ++i) {
        int key = (t * 61 + i * 7) % kKeys;
        cache.put(key, key * 100 + t);
        int value = 0;
        if (cache.get(key, value)) {  // value may be rewritten by others at once
          assert(value / 100 == key && value % 100 < kThreads);
        }
        if (i % 4 == 0) cache.erase(key);
        assert(cache.size() <= cache.capacity());
      }
    });
  }
  for (std::thread& w : workers) w.join();
  assert(cache.size() > 0 && cache.size() <= cache.capacity());
}

}  // namespace

int main() {
  testEvictionOrder();
  testErase();
  testConcurrentAccess();
  std::cout << "All LruCache tests passed.\n";
  return 0;
}
