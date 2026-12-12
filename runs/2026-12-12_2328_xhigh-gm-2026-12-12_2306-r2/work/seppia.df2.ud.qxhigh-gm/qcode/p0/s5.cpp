// Thread-safe LRU cache with unit tests (C++17). Build (asserts must stay on):
//   g++ -std=c++17 -O2 -pthread lru_cache.cpp && ./a.out
#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <optional>
#include <random>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// LRU cache: entries_ front is the most recently used item, back is the
// eviction victim. Every public member locks an internal mutex, so a single
// instance may be shared by many threads; get() returns a copy, never a
// reference into the cache, so nothing escapes the critical section.
template <typename Key, typename Value>
class LruCache {
 public:
  using ListIt = typename std::list<std::pair<Key, Value>>::iterator;

  explicit LruCache(std::size_t capacity) : capacity_(capacity) {
    assert(capacity != 0 && "capacity must be positive");
  }
  LruCache(const LruCache&) = delete;
  LruCache& operator=(const LruCache&) = delete;

  // Copy of the mapped value, or nullopt when absent. A hit refreshes recency.
  std::optional<Value> get(const Key& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = index_.find(key);
    if (it == index_.end()) return std::nullopt;
    entries_.splice(entries_.begin(), entries_, it->second);  // O(1) move-to-front
    return it->second->second;
  }

  // Insert or overwrite (overwrite never grows the cache) and mark the entry
  // most recently used; drop the least recently used entry when over capacity.
  void put(const Key& key, const Value& value) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (auto it = index_.find(key); it != index_.end()) {
      it->second->second = value;
      entries_.splice(entries_.begin(), entries_, it->second);
      return;
    }
    entries_.emplace_front(key, value);
    index_.emplace(key, entries_.begin());
    if (index_.size() > capacity_) {
      index_.erase(entries_.back().first);
      entries_.pop_back();
    }
  }

  // Removes key; true if it was present, false if it was absent.
  bool erase(const Key& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = index_.find(key);
    if (it == index_.end()) return false;
    entries_.erase(it->second);
    index_.erase(it);
    return true;
  }

  bool contains(const Key& key) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return index_.find(key) != index_.end();
  }
  std::size_t size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return index_.size();
  }
  std::size_t capacity() const noexcept { return capacity_; }

 private:
  mutable std::mutex mutex_;
  const std::size_t capacity_;
  std::list<std::pair<Key, Value>> entries_;  // front = MRU ... back = LRU
  std::unordered_map<Key, ListIt> index_;
};

namespace {
using IntCache = LruCache<int, int>;

void testEvictionOrder() {
  LruCache<int, std::string> c(2);
  assert(c.capacity() == 2 && c.size() == 0 && !c.get(7));  // miss on empty cache
  c.put(1, "one");
  c.put(2, "two");
  assert(c.get(1) == std::string("one"));  // 1 becomes MRU, so 2 is the victim
  c.put(3, "three");
  assert(!c.contains(2) && c.size() == 2);
  assert(c.get(1) == std::string("one") && c.get(3) == std::string("three"));
  assert(c.get(3) == std::string("three"));  // touch 3, so 1 is next victim
  c.put(4, "four");
  assert(!c.contains(1) && c.get(3) == std::string("three") &&
         c.get(4) == std::string("four") && c.size() == 2);
}

void testUpdateExistingKey() {
  IntCache c(3);
  c.put(1, 10);
  c.put(2, 20);
  c.put(1, 11);  // overwrite: no growth, recency refreshed
  assert(c.size() == 2 && c.get(1) == 11);
  c.put(3, 30);
  c.put(4, 40);  // 2 was the least recently used entry
  assert(!c.contains(2) && c.size() == 3);
  assert(c.get(1) == 11 && c.get(3) == 30 && c.get(4) == 40);
}

void testErase() {
  LruCache<std::string, int> c(3);
  c.put("a", 1);
  c.put("b", 2);
  assert(c.erase("a") && !c.erase("a"));  // second erase is a no-op
  assert(!c.contains("a"));
  c.put("c", 3);
  c.put("d", 4);  // the erased slot was freed, so "b" survives
  assert(c.size() == 3 && c.get("b") == 2);
  assert(c.get("c") == 3 && c.get("d") == 4 && !c.contains("z"));
}

void testCapacityOne() {
  IntCache c(1);
  c.put(1, 1);
  c.put(2, 2);  // capacity 1 evicts 1 immediately
  assert(c.size() == 1 && !c.contains(1) && c.get(2) == 2);
  c.put(2, 7);
  assert(c.size() == 1 && c.get(2) == 7);
}

void testConcurrentAccess() {
  constexpr int kThreads = 4, kPer = 5000, kHalf = kPer / 2;
  IntCache cache(kThreads * kPer);  // sized so no eviction can happen here
  const auto val = [](int k) { return k * 2; };
  auto runAll = [&](auto fn) {
    std::vector<std::thread> pool;
    for (int t = 0; t < kThreads; ++t) pool.emplace_back(fn, t);
    for (auto& th : pool) th.join();
  };
  auto fill = [&](int t) {  // concurrent put/get over a private key range
    std::mt19937 rng(0x9E3779B9u + static_cast<unsigned>(t));
    std::uniform_int_distribution<int> pick(0, kPer - 1);
    for (int i = 0; i < kPer; ++i) {
      const int key = t * kPer + i;
      cache.put(key, val(key));
      cache.get(key);
      cache.get(t * kPer + pick(rng));
    }
  };
  auto churn = [&](int t) {  // concurrent erase + reads of untouched keys
    for (int i = 0; i < kHalf; ++i) assert(cache.erase(t * kPer + i));
    const int other = (t + 1) % kThreads;
    for (int i = kHalf; i < kPer; ++i) {
      assert(cache.get(t * kPer + i) == val(t * kPer + i));
      assert(cache.get(other * kPer + i) == val(other * kPer + i));
    }
  };
  runAll(fill);
  runAll(churn);
  for (int t = 0; t < kThreads; ++t)
    for (int i = 0; i < kPer; ++i) {
      const int key = t * kPer + i;
      assert(i < kHalf ? !cache.contains(key) : cache.get(key) == val(key));
    }
  assert(cache.size() == static_cast<std::size_t>(kThreads * (kPer - kHalf)));
}

void testConcurrentEviction() {
  IntCache cache(64);  // tiny capacity: hammers eviction under contention
  std::vector<std::thread> pool;
  for (int t = 0; t < 4; ++t)
    pool.emplace_back([&cache, t] {
      std::mt19937 rng(1000u + static_cast<unsigned>(t));
      for (int i = 0; i < 20000; ++i) {
        const int key = static_cast<int>(rng() % 200);
        if (i % 4 == 0) cache.erase(key);
        else { cache.put(key, key); assert(cache.get(key) == key); }
        assert(cache.size() <= cache.capacity());
      }
    });
  for (auto& th : pool) th.join();
  assert(cache.size() <= cache.capacity());
}
}  // namespace

int main() {
  testEvictionOrder();
  testUpdateExistingKey();
  testErase();
  testCapacityOne();
  testConcurrentAccess();
  testConcurrentEviction();
}
