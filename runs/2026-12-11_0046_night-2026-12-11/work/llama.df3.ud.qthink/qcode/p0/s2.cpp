// Thread-safe LRU cache in C++17, with assert-based unit tests.
#include <cassert>
#include <cstddef>
#include <cstdio>
#include <list>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename Key, typename Value>
class LruCache {
 public:
  using Size = std::size_t;
  explicit LruCache(Size capacity) : capacity_(capacity) {}

  Size capacity() const { std::lock_guard<std::mutex> lk(m_); return capacity_; }
  Size size() const { std::lock_guard<std::mutex> lk(m_); return order_.size(); }

  // False when the key is absent; a hit refreshes the key's recency.
  bool get(const Key& key, Value& out) {
    std::lock_guard<std::mutex> lk(m_);
    auto it = index_.find(key);
    if (it == index_.end()) return false;
    order_.splice(order_.begin(), order_, it->second);  // move to MRU end
    out = it->second->second;
    return true;
  }

  // Inserts or updates a key, evicting least-recently-used keys past capacity.
  void put(const Key& key, const Value& value) {
    std::lock_guard<std::mutex> lk(m_);
    if (auto it = index_.find(key); it != index_.end()) {
      it->second->second = value;
      order_.splice(order_.begin(), order_, it->second);
      return;
    }
    if (capacity_ == 0) return;  // a zero-capacity cache stores nothing
    order_.emplace_front(key, value);
    index_.emplace(key, order_.begin());
    while (order_.size() > capacity_) {
      index_.erase(order_.back().first);
      order_.pop_back();
    }
  }

  bool erase(const Key& key) {
    std::lock_guard<std::mutex> lk(m_);
    auto it = index_.find(key);
    if (it == index_.end()) return false;
    order_.erase(it->second);
    index_.erase(it);
    return true;
  }

  // Keys from least to most recently used (diagnostics and tests).
  std::vector<Key> lruOrder() const {
    std::lock_guard<std::mutex> lk(m_);
    std::vector<Key> keys;
    keys.reserve(order_.size());
    for (auto it = order_.rbegin(); it != order_.rend(); ++it) keys.push_back(it->first);
    return keys;
  }

 private:
  using Entry = std::pair<Key, Value>;
  using EntryList = std::list<Entry>;
  mutable std::mutex m_;
  const Size capacity_;
  EntryList order_;  // front == most recently used, back == next to evict
  std::unordered_map<Key, EntryList::iterator> index_;
};

namespace {

void testPutGetAndUpdate() {
  LruCache<int, std::string> cache(3);
  std::string value;
  assert(cache.size() == 0);
  assert(!cache.get(42, value));
  cache.put(1, "one");
  cache.put(2, "two");
  assert(cache.size() == 2);
  assert(cache.get(1, value) && value == "one");
  cache.put(1, "uno");  // update: size unchanged, value replaced
  assert(cache.size() == 2);
  assert(cache.get(1, value) && value == "uno");
  assert(cache.lruOrder() == std::vector<int>({2, 1}));
}

void testEvictionOrder() {
  LruCache<int, int> cache(3);
  cache.put(1, 10);
  cache.put(2, 20);
  cache.put(3, 30);
  assert(cache.size() == 3);
  assert(cache.lruOrder() == std::vector<int>({1, 2, 3}));
  int v = 0;
  assert(cache.get(1, v) && v == 10);  // 1 is refreshed, so 2 is the victim
  assert(cache.lruOrder() == std::vector<int>({2, 3, 1}));
  cache.put(4, 40);
  assert(cache.size() == 3);
  assert(!cache.get(2, v));  // evicted
  assert(cache.get(1, v) && v == 10);
  assert(cache.get(3, v) && v == 30);
  assert(cache.get(4, v) && v == 40);
  assert(cache.lruOrder() == std::vector<int>({1, 3, 4}));
}

void testCapacityEdgeCases() {
  int v = 0;
  LruCache<int, int> tiny(1);
  tiny.put(7, 7);
  tiny.put(8, 8);
  assert(tiny.size() == 1);
  assert(!tiny.get(7, v) && tiny.get(8, v) && v == 8);
  LruCache<int, int> none(0);
  none.put(1, 1);
  none.put(2, 2);
  assert(none.size() == 0 && none.lruOrder().empty());
  assert(!none.get(1, v) && !none.get(2, v));
  assert(!none.erase(1));
}

void testErase() {
  LruCache<int, int> cache(3);
  cache.put(1, 1);
  cache.put(2, 2);
  cache.put(3, 3);
  int v = 0;
  assert(cache.erase(2));
  assert(!cache.erase(2));  // already removed
  assert(cache.size() == 2 && !cache.get(2, v));
  assert(cache.get(1, v) && v == 1);
  assert(cache.get(3, v) && v == 3);
  cache.put(4, 4);  // the erased slot is reusable without eviction
  assert(cache.size() == 3 && cache.get(4, v) && v == 4);
  assert(cache.lruOrder() == std::vector<int>({1, 3, 4}));
}

void testConcurrentAccess() {
  constexpr int kThreads = 4;
  constexpr int kIters = 5000;
  constexpr int kKeys = 120;
  LruCache<int, int> cache(64);
  std::vector<std::thread> workers;
  workers.reserve(kThreads);
  for (int t = 0; t < kThreads; ++t) {
    workers.emplace_back([&cache, t] {
      int v = 0;
      for (int i = 0; i < kIters; ++i) {
        const int key = (i + t) % kKeys;  // overlapping keys -> shared contention
        cache.put(key, t * kIters + i);
        cache.get(key, v);  // result intentionally not asserted: another
        if (i % 5 == 0) cache.erase(key);  // thread may have evicted the key
        assert(cache.size() <= cache.capacity());
      }
    });
  }
  for (std::thread& w : workers) w.join();
  assert(cache.size() <= cache.capacity());
  int v = 0;
  cache.put(1000, 1000);
  assert(cache.get(1000, v) && v == 1000);  // still consistent afterwards
}

}  // namespace

int main() {
  testPutGetAndUpdate();
  testEvictionOrder();
  testCapacityEdgeCases();
  testErase();
  testConcurrentAccess();
  std::puts("All LRU cache tests passed.");
  return 0;
}
