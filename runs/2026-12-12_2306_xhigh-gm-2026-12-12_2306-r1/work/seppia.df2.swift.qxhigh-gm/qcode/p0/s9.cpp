// Thread-safe LRU cache template (C++17) with self-checking unit tests.
#include <cassert>
#include <iostream>
#include <list>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename Key, typename Value>
class LruCache {
 public:
  explicit LruCache(std::size_t capacity) : capacity_(capacity) {
    assert(capacity > 0 && "LRU cache capacity must be positive");
  }
  LruCache(const LruCache&) = delete;
  LruCache& operator=(const LruCache&) = delete;

  // Returns the cached value and marks `key` most-recently-used, else nullopt.
  std::optional<Value> get(const Key& key) {
    std::lock_guard<std::mutex> lock(mu_);
    auto it = index_.find(key);
    if (it == index_.end()) return std::nullopt;  // miss does not insert
    items_.splice(items_.begin(), items_, it->second);  // refresh recency
    return it->second->second;
  }

  // Inserts or updates `key`; evicts the least-recently-used entry if needed.
  void put(const Key& key, const Value& value) {
    std::lock_guard<std::mutex> lock(mu_);
    if (auto it = index_.find(key); it != index_.end()) {  // update in place
      it->second->second = value;
      items_.splice(items_.begin(), items_, it->second);
      return;
    }
    items_.emplace_front(key, value);
    index_.emplace(key, items_.begin());
    if (index_.size() > capacity_) {  // tail is the least recently used
      index_.erase(items_.back().first);
      items_.pop_back();
    }
  }

  // Erases `key`; returns true if it was present.
  bool erase(const Key& key) {
    std::lock_guard<std::mutex> lock(mu_);
    if (auto it = index_.find(key); it != index_.end()) {
      items_.erase(it->second);
      index_.erase(it);
      return true;
    }
    return false;
  }

  std::size_t size() const {
    std::lock_guard<std::mutex> lock(mu_);
    return index_.size();
  }
  bool contains(const Key& key) { return get(key).has_value(); }

 private:
  using List = std::list<std::pair<Key, Value>>;  // front = most recent
  std::size_t capacity_;
  mutable std::mutex mu_;
  List items_;
  std::unordered_map<Key, typename List::iterator> index_;
};

static void test_eviction_order() {
  LruCache<int, int> cache(3);
  cache.put(1, 10); cache.put(2, 20); cache.put(3, 30);  // MRU->LRU: 3,2,1
  assert(cache.get(1) == 10);                            // order: 1,3,2
  cache.put(4, 40);                                      // evicts 2
  assert(!cache.get(2) && cache.size() == 3);
  assert(cache.get(1) == 10 && cache.get(3) == 30 && cache.get(4) == 40);
  cache.put(5, 50);  // after the reads above, 1 is the LRU entry
  assert(!cache.get(1) && cache.size() == 3);
  assert(cache.get(3) == 30 && cache.get(4) == 40 && cache.get(5) == 50);
}

static void test_update_existing_key() {
  LruCache<std::string, std::string> cache(2);
  cache.put("a", "1");
  cache.put("b", "2");
  cache.put("a", "updated");  // update keeps size and refreshes "a"
  assert(cache.size() == 2);
  cache.put("c", "3");  // "b" is the LRU entry and gets evicted
  assert(cache.size() == 2 && !cache.get("b"));
  assert(cache.get("a") == "updated" && cache.get("c") == "3");
  assert(cache.contains("c"));
}

static void test_erase() {
  LruCache<int, int> cache(2);
  cache.put(1, 1); cache.put(2, 4);
  assert(cache.erase(1) && cache.size() == 1);  // erase frees a slot
  cache.put(3, 9);                              // now no eviction is needed
  assert(cache.size() == 2 && cache.get(2) == 4 && cache.get(3) == 9);
  assert(!cache.erase(1) && !cache.get(1));
  assert(!cache.erase(1) && cache.size() == 2);
}

static void test_capacity_one_and_misses() {
  LruCache<int, int> cache(1);
  cache.put(1, 1);
  assert(!cache.get(42) && cache.size() == 1);  // a miss must not insert
  cache.put(2, 2);
  assert(cache.size() == 1 && !cache.get(1) && cache.get(2) == 2);
}

static void test_concurrent_access() {
  constexpr std::size_t kCapacity = 25;
  constexpr int kKeys = 100, kRounds = 2000;
  LruCache<int, int> cache(kCapacity);
  std::vector<std::thread> threads;
  for (int t = 0; t < 4; ++t) {
    threads.emplace_back([&cache, t] {
      for (int i = 0; i < kRounds; ++i) {
        const int key = (t * 31 + i * 7) % kKeys;
        cache.put(key, key * key);
        (void)cache.get(key);
        if (i % 5 == 0) cache.erase(key);
      }
    });
  }
  for (auto& th : threads) th.join();

  assert(cache.size() <= kCapacity);
  for (int key = 0; key < kKeys; ++key) {  // survivors keep canonical values
    if (auto v = cache.get(key)) assert(*v == key * key);
  }
  for (int key = 0; key < kKeys; ++key) cache.put(key, key * key);
  assert(cache.size() == kCapacity);
}

int main() {
  test_eviction_order();
  test_update_existing_key();
  test_erase();
  test_capacity_one_and_misses();
  test_concurrent_access();
  std::cout << "all tests passed\n";
  return 0;
}
