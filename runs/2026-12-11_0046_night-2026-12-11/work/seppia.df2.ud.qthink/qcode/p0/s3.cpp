#include <atomic>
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

// Thread-safe LRU cache. Every public operation holds one mutex; recency lives in
// a std::list (front == most recently used, back == next to evict) and lookups in an
// unordered_map of list iterators, so get/put/erase are all O(1).
template <typename Key, typename Value>
class LruCache {
 public:
  explicit LruCache(std::size_t capacity) : capacity_(capacity) {}

  // Returns the value for `key` and promotes it to most recently used.
  std::optional<Value> get(const Key& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = index_.find(key);
    if (it == index_.end()) return std::nullopt;
    items_.splice(items_.begin(), items_, it->second);
    return it->second->second;
  }

  // Inserts or updates `key`; returns the evicted entry if capacity was exceeded.
  std::optional<std::pair<Key, Value>> put(const Key& key, Value value) {
    std::optional<std::pair<Key, Value>> evicted;
    std::lock_guard<std::mutex> lock(mutex_);
    if (auto it = index_.find(key); it != index_.end()) {  // update existing key
      it->second->second = std::move(value);
      items_.splice(items_.begin(), items_, it->second);
      return evicted;  // an update never causes an eviction
    }
    if (capacity_ == 0) return evicted;  // degenerate cache stores nothing
    items_.emplace_front(key, std::move(value));
    index_.emplace(key, items_.begin());
    if (items_.size() > capacity_) {
      evicted = std::move(items_.back());
      index_.erase(evicted->first);
      items_.pop_back();
    }
    return evicted;
  }

  // Returns true if `key` was present and has been removed.
  bool erase(const Key& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = index_.find(key);
    if (it == index_.end()) return false;
    items_.erase(it->second);
    index_.erase(it);
    return true;
  }

  std::size_t size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return index_.size();
  }
  bool empty() const { return size() == 0; }
  std::size_t capacity() const { return capacity_; }

  // Diagnostic helper used by the tests: keys, most recently used first.
  std::vector<Key> keysMostRecentFirst() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<Key> keys;
    keys.reserve(items_.size());
    for (const auto& item : items_) keys.push_back(item.first);
    return keys;
  }

 private:
  using Item = std::pair<Key, Value>;
  std::list<Item> items_;
  std::unordered_map<Key, typename std::list<Item>::iterator> index_;
  std::size_t capacity_;
  mutable std::mutex mutex_;
};

namespace {

int valueFor(int key) { return key * 7 + 1; }

void testGetPutAndCapacity() {
  LruCache<int, int> cache(2);
  assert(cache.empty() && cache.size() == 0 && cache.capacity() == 2);
  assert(!cache.get(42).has_value());
  cache.put(1, 10);
  assert(cache.get(1).value() == 10 && cache.size() == 1);
  cache.put(2, 20);
  auto evicted = cache.put(3, 30);  // over capacity: least used key 1 goes
  assert(evicted && evicted->first == 1 && evicted->second == 10);
  assert(!cache.get(1).has_value() && cache.get(2) && cache.get(3));
  assert(cache.size() == 2);
  LruCache<int, int> zero(0);
  zero.put(1, 10);
  assert(zero.empty() && !zero.get(1).has_value());
}

void testEvictionOrder() {
  LruCache<int, int> cache(3);
  cache.put(1, 10);
  cache.put(2, 20);
  cache.put(3, 30);
  assert((cache.keysMostRecentFirst() == std::vector<int>({3, 2, 1})));
  assert(cache.get(1).value() == 10);  // reading 1 makes 2 the new LRU victim
  assert((cache.keysMostRecentFirst() == std::vector<int>({1, 3, 2})));
  auto evicted = cache.put(4, 40);
  assert(evicted && evicted->first == 2 && evicted->second == 20);
  assert(!cache.get(2).has_value());
  assert(cache.get(1) && cache.get(3) && cache.get(4) && cache.size() == 3);
  assert((cache.keysMostRecentFirst() == std::vector<int>({4, 1, 3})));
  LruCache<int, int> one(1);
  one.put(7, 70);
  auto dropped = one.put(8, 80);
  assert(dropped && dropped->first == 7 && !one.get(7).has_value());
}

void testUpdateExistingKey() {
  LruCache<int, std::string> cache(2);
  cache.put(1, "a");
  cache.put(2, "b");
  auto evicted = cache.put(1, "A");  // update, not an insert
  assert(!evicted.has_value() && cache.size() == 2);
  assert(cache.get(1).value() == "A");
  assert(cache.get(2).has_value());
  // The update refreshed key 1, so key 2 is now the eviction candidate.
  auto next = cache.put(3, "c");
  assert(next && next->first == 2 && next->second == "b");
  assert(!cache.get(2).has_value() && cache.get(1) && cache.get(3));
  assert(cache.get(1).value() == "A" && cache.size() == 2);
}

void testErase() {
  LruCache<int, int> cache(3);
  cache.put(1, 1);
  cache.put(2, 2);
  cache.put(3, 3);
  assert(cache.erase(2) && !cache.erase(2));  // second erase finds nothing
  assert(cache.size() == 2 && !cache.get(2).has_value());
  assert((cache.keysMostRecentFirst() == std::vector<int>({3, 1})));
  assert(!cache.put(4, 4).has_value());  // room for 4 now that 2 is gone
  assert(cache.get(1) && cache.get(3) && cache.get(4) && cache.size() == 3);
  auto victim = cache.put(5, 5);  // order is [4, 1, 3]; 3 is the LRU entry
  assert(victim && victim->first == 3 && !cache.get(3).has_value());
  assert(cache.get(5) && cache.size() == 3);
}

void testConcurrentAccess() {
  constexpr int kKeySpace = 128, kIters = 20000, kThreads = 4, kCap = 50;
  LruCache<int, int> cache(kCap);
  std::atomic<int> started{0}, gate{0};
  std::atomic<long> ops{0};
  std::vector<std::thread> threads;
  threads.reserve(kThreads);
  for (int t = 0; t < kThreads; ++t)
    threads.emplace_back([&, t] {
      std::mt19937 rng(1234u + static_cast<unsigned>(t) * 7919u);
      started.fetch_add(1);
      while (gate.load() == 0) std::this_thread::yield();  // start together
      for (int i = 0; i < kIters; ++i) {
        const int key = static_cast<int>(rng() % kKeySpace);
        const int op = static_cast<int>(rng() % 10);
        if (op < 4) {  // get
          auto value = cache.get(key);
          assert(!value.has_value() || value.value() == valueFor(key));
        } else if (op < 9) {  // put
          cache.put(key, valueFor(key));
        } else {  // erase
          cache.erase(key);
        }
        ++ops;
      }
      assert(cache.keysMostRecentFirst().size() == cache.size());
    });
  while (started.load() != kThreads) std::this_thread::yield();
  gate.store(1);
  for (auto& thread : threads) thread.join();
  assert(ops.load() == static_cast<long>(kThreads) * kIters);
  assert(cache.size() > 0 && cache.size() <= static_cast<std::size_t>(kCap));
  for (int key = 0; key < kKeySpace; ++key) {  // serial integrity pass
    auto value = cache.get(key);
    assert(!value.has_value() || value.value() == valueFor(key));
  }
  for (int key = 0; key < kKeySpace; ++key) {  // every key round-trips
    cache.put(key, valueFor(key));
    assert(cache.get(key).value() == valueFor(key));
  }
  assert(cache.size() == static_cast<std::size_t>(kCap));
}

}  // namespace

int main() {
  testGetPutAndCapacity();
  testEvictionOrder();
  testUpdateExistingKey();
  testErase();
  testConcurrentAccess();
  return 0;  // all asserts passed
}
