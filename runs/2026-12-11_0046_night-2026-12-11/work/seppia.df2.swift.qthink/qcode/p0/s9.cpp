// Thread-safe LRU cache in C++17.  Build: g++ -std=c++17 -pthread lru_cache.cpp
#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <optional>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename Key, typename Value>
class LRUCache {
 public:
  explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

  // Returns a copy of the stored value and marks the entry most-recently-used.
  std::optional<Value> get(const Key& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = map_.find(key);
    if (it == map_.end()) return std::nullopt;
    entries_.splice(entries_.begin(), entries_, it->second);
    return it->second->second;
  }

  // Inserts or updates a key.  Returns the value evicted, if any.
  std::optional<Value> put(const Key& key, Value value) {
    std::optional<Value> evicted;
    std::lock_guard<std::mutex> lock(mutex_);
    if (capacity_ == 0) return evicted;
    if (auto it = map_.find(key); it != map_.end()) {
      it->second->second = std::move(value);
      entries_.splice(entries_.begin(), entries_, it->second);
      return evicted;
    }
    entries_.emplace_front(key, std::move(value));
    map_[key] = entries_.begin();
    if (entries_.size() > capacity_) {
      auto last = std::prev(entries_.end());  // least-recently-used
      evicted = last->second;
      map_.erase(last->first);
      entries_.erase(last);
    }
    return evicted;
  }

  bool erase(const Key& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = map_.find(key);
    if (it == map_.end()) return false;
    entries_.erase(it->second);
    map_.erase(it);
    return true;
  }

  std::size_t size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return map_.size();
  }
  std::size_t capacity() const { return capacity_; }

 private:
  using Entry = std::pair<Key, Value>;
  using List = std::list<Entry>;  // front = most recent, back = next evicted

  List entries_;
  std::unordered_map<Key, List::iterator> map_;
  mutable std::mutex mutex_;
  std::size_t capacity_;
};

void test_eviction_order() {
  LRUCache<int, int> cache(3);
  cache.put(1, 10);
  cache.put(2, 20);
  cache.put(3, 30);
  assert(cache.get(1).value() == 10);  // 1 becomes most recent; 2 is now LRU.
  auto evicted = cache.put(4, 40);
  assert(evicted.has_value() && evicted.value() == 20);
  assert(cache.size() == 3);
  assert(!cache.get(2).has_value());
  assert(cache.get(1).value() == 10 && cache.get(3).value() == 30);
  assert(cache.get(4).value() == 40);
  assert(!cache.get(99).has_value());
  cache.put(5, 50);  // evicts 3 (LRU after the gets above).
  assert(!cache.get(3).has_value());
}

void test_update_existing_key() {
  LRUCache<std::string, int> cache(2);
  cache.put("a", 1);
  cache.put("b", 2);
  auto evicted = cache.put("a", 11);
  assert(!evicted.has_value());      // update must not evict
  assert(cache.size() == 2);
  assert(cache.get("a").value() == 11);
  cache.put("c", 3);                 // "a" is most recent, so "b" goes.
  assert(!cache.get("b").has_value());
  assert(cache.get("a").value() == 11);
  assert(cache.get("c").value() == 3);
}

void test_erase() {
  LRUCache<int, int> cache(4);
  cache.put(1, 100);
  cache.put(2, 200);
  assert(cache.erase(1));
  assert(!cache.erase(1));
  assert(cache.size() == 1);
  assert(!cache.get(1).has_value());
  cache.put(1, 111);                 // re-insert after erase works
  assert(cache.get(1).value() == 111);
  assert(cache.get(2).value() == 200);
}

void test_concurrent_access() {
  constexpr std::size_t kCapacity = 64;
  constexpr int kThreads = 4;
  constexpr int kOps = 5000;
  LRUCache<int, long long> cache(kCapacity);
  std::vector<std::thread> threads;
  threads.reserve(kThreads);
  for (int t = 0; t < kThreads; ++t) {
    threads.emplace_back([&cache, t]() {
      for (int i = 0; i < kOps; ++i) {
        int key = (t * kOps + i) % 500;
        cache.put(key, static_cast<long long>(key) * (t + 1));
        cache.get(key);
        if (i % 7 == 0) cache.erase((key + 1) % 500);
        assert(cache.size() <= cache.capacity());
      }
    });
  }
  for (auto& th : threads) th.join();
  assert(cache.size() <= kCapacity);
  cache.put(7, 777);
  assert(cache.get(7).value() == 777);
}

int main() {
  test_eviction_order();
  test_update_existing_key();
  test_erase();
  test_concurrent_access();
  return 0;
}
