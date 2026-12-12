#include <cassert>
#include <cstddef>
#include <iostream>
#include <list>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Thread-safe LRU cache. order_ front == most recently used, back == LRU.
template <typename Key, typename Value>
class LruCache {
 public:
  explicit LruCache(std::size_t capacity) : capacity_(capacity) {
    assert(capacity != 0 && "capacity must be positive");
  }
  LruCache(const LruCache&) = delete;
  LruCache& operator=(const LruCache&) = delete;

  std::optional<Value> get(const Key& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = index_.find(key);
    if (it == index_.end()) { ++misses_; return std::nullopt; }
    order_.splice(order_.begin(), order_, it->second);  // promote to MRU
    ++hits_;
    return it->second->second;
  }

  void put(const Key& key, const Value& value) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (auto it = index_.find(key); it != index_.end()) {  // update in place
      it->second->second = value;
      order_.splice(order_.begin(), order_, it->second);
      return;
    }
    if (index_.size() == capacity_) {  // evict least recently used
      index_.erase(order_.back().first);
      order_.pop_back();
      ++evictions_;
    }
    order_.emplace_front(key, value);
    index_.emplace(key, order_.begin());
  }

  bool erase(const Key& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = index_.find(key);
    if (it == index_.end()) { return false; }
    order_.erase(it->second);
    index_.erase(it);
    return true;
  }

  bool contains(const Key& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    return index_.find(key) != index_.end();
  }

  std::size_t size() const { std::lock_guard<std::mutex> l(mutex_); return index_.size(); }
  std::size_t hits() const { std::lock_guard<std::mutex> l(mutex_); return hits_; }
  std::size_t misses() const { std::lock_guard<std::mutex> l(mutex_); return misses_; }
  std::size_t evictions() const { std::lock_guard<std::mutex> l(mutex_); return evictions_; }

 private:
  mutable std::mutex mutex_;
  const std::size_t capacity_;
  std::list<std::pair<Key, Value>> order_;
  using Iter = typename std::list<std::pair<Key, Value>>::iterator;
  std::unordered_map<Key, Iter> index_;
  std::size_t hits_ = 0, misses_ = 0, evictions_ = 0;
};

void testBasic() {
  LruCache<std::string, int> c(4);
  assert(c.size() == 0 && !c.contains("x"));
  c.put("x", 1);
  assert(*c.get("x") == 1 && c.size() == 1);
  assert(!c.get("y").has_value());
  assert(c.hits() == 1 && c.misses() == 1 && c.evictions() == 0);
}

void testEvictionOrder() {
  LruCache<std::string, int> c(3);
  c.put("a", 1); c.put("b", 2); c.put("c", 3);
  (void)c.get("a");                 // "a" becomes MRU, so "b" is LRU
  c.put("d", 4);                    // evicts "b"
  assert(!c.contains("b") && c.contains("a") && c.contains("c") && c.contains("d"));
  c.put("e", 5);                    // evicts "c"
  assert(!c.contains("c") && c.contains("a") && c.contains("d") && c.contains("e"));
  assert(c.size() == 3 && c.evictions() == 2);
}

void testUpdate() {
  LruCache<int, int> c(2);
  c.put(1, 10); c.put(2, 20);
  c.put(1, 11);                     // update: no growth, no eviction, 1 -> MRU
  assert(c.size() == 2 && c.evictions() == 0 && *c.get(1) == 11);
  c.put(3, 30);
  assert(!c.contains(2) && c.contains(1) && c.contains(3));
}

void testErase() {
  LruCache<int, int> c(3);
  c.put(1, 1); c.put(2, 2); c.put(3, 3);
  assert(!c.erase(9) && c.size() == 3);
  assert(c.erase(2) && !c.contains(2) && c.size() == 2);
  c.put(4, 4);                      // LRU is now 1
  assert(!c.contains(1) && c.contains(3) && c.contains(4));
  assert(c.erase(3) && !c.contains(3) && c.size() == 2);
  assert(*c.get(4) == 4 && !c.contains(1));
}

void testCapacityOne() {
  LruCache<int, int> c(1);
  c.put(1, 1);
  assert(*c.get(1) == 1);
  c.put(2, 2);
  assert(!c.contains(1) && *c.get(2) == 2 && c.size() == 1);
  c.put(2, 7);
  assert(c.size() == 1 && c.evictions() == 1 && *c.get(2) == 7);
}

void testConcurrent() {
  constexpr int kThreads = 4, kPer = 50, kKeys = kThreads * kPer;
  LruCache<int, int> cache(kKeys / 2);
  std::vector<std::thread> ts;
  for (int t = 0; t < kThreads; ++t) {
    ts.emplace_back([&cache, t] {
      for (int i = 0; i < kPer; ++i) {
        const int key = t * kPer + i;      // distinct key range per thread
        cache.put(key, key * 2);
        assert(*cache.get(key) == key * 2);
        cache.erase(key + 1000);           // always absent
        (void)cache.size();
      }
    });
  }
  for (auto& t : ts) t.join();
  assert(cache.size() == kKeys / 2 && cache.evictions() == kKeys - kKeys / 2);

  LruCache<int, int> shared(16);           // heavy contention on 16 shared keys
  for (int k = 0; k < 16; ++k) shared.put(k, k);
  for (int t = 0; t < kThreads; ++t) {
    ts.emplace_back([&shared, t] {
      for (int i = 0; i < 2000; ++i) {
        const int key = (t * 7 + i) % 16;
        shared.put(key, key);
        assert(*shared.get(key) == key);
        shared.erase(key + 16);
        (void)shared.contains(key);
      }
    });
  }
  for (auto& t : ts) t.join();
  assert(shared.size() == 16);
  for (int k = 0; k < 16; ++k) assert(*shared.get(k) == k);
}

int main() {
  testBasic();
  testEvictionOrder();
  testUpdate();
  testErase();
  testCapacityOne();
  testConcurrent();
  std::cout << "all tests passed\n";
  return 0;
}
