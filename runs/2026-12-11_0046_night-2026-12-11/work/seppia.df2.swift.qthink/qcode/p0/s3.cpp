// Thread-safe LRU cache (C++17) with unit tests. Build: g++ -std=c++17 -pthread -O1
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

template <typename K, typename V>
class LRUCache {
 public:
  using List = std::list<std::pair<K, V>>;

  explicit LRUCache(std::size_t capacity) : capacity_(capacity) { assert(capacity_ > 0); }
  LRUCache(const LRUCache&) = delete;
  LRUCache& operator=(const LRUCache&) = delete;

  // Returns the value for |key|, promoting it to most-recently-used.
  std::optional<V> get(const K& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = index_.find(key);
    if (it == index_.end()) return std::nullopt;
    touch(it->second);
    return it->second->second;
  }

  // Inserts or updates |key|; evicts the least-recently-used entry if at capacity.
  void put(const K& key, const V& value) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (auto it = index_.find(key); it != index_.end()) {
      it->second->second = value;
      touch(it->second);
      return;
    }
    if (index_.size() >= capacity_) {
      index_.erase(list_.back().first);
      list_.pop_back();
    }
    list_.push_front(List::value_type{key, value});
    index_.emplace(key, list_.begin());
  }

  bool erase(const K& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = index_.find(key);
    if (it == index_.end()) return false;
    list_.erase(it->second);
    index_.erase(it);
    return true;
  }

  std::size_t size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return index_.size();
  }
  std::size_t capacity() const { return capacity_; }

  // Keys ordered least-recently-used first (i.e., eviction order).
  std::vector<K> lruOrder() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<K> keys;
    keys.reserve(list_.size());
    for (auto it = list_.rbegin(); it != list_.rend(); ++it) keys.push_back(it->first);
    return keys;
  }

 private:
  void touch(typename List::iterator it) { list_.splice(list_.begin(), list_, it); }

  mutable std::mutex mutex_;
  std::size_t capacity_;
  List list_;  // front == most recently used, back == eviction candidate
  std::unordered_map<K, typename List::iterator> index_;
};

static void testEvictionOrder() {
  LRUCache<int, int> c(3);
  c.put(1, 10); c.put(2, 20); c.put(3, 30);
  assert(c.capacity() == 3 && c.size() == 3);
  assert((c.lruOrder() == std::vector<int>{1, 2, 3}));
  assert(c.get(1).value() == 10);  // 1 becomes MRU
  assert((c.lruOrder() == std::vector<int>{2, 3, 1}));
  c.put(4, 40);  // evicts LRU key 2
  assert(!c.get(2).has_value() && c.size() == 3);
  assert((c.lruOrder() == std::vector<int>{3, 1, 4}));
  LRUCache<int, int> tiny(1);
  tiny.put(7, 70); tiny.put(8, 80);
  assert(!tiny.get(7).has_value() && tiny.get(8).value() == 80 && tiny.size() == 1);
}

static void testUpdateExistingKey() {
  LRUCache<std::string, int> c(2);
  c.put("a", 1); c.put("b", 2);
  c.put("a", 11);  // update: no eviction, refreshes recency
  assert(c.size() == 2);
  assert(c.get("a").value() == 11);
  assert((c.lruOrder() == std::vector<std::string>{"b", "a"}));
  c.put("c", 3);  // evicts "b"
  assert(!c.get("b").has_value());
  assert(c.get("a").value() == 11 && c.get("c").value() == 3 && c.size() == 2);
}

static void testErase() {
  LRUCache<int, int> c(4);
  for (int i = 0; i < 4; ++i) c.put(i, i * i);
  assert(c.size() == 4 && c.erase(2));
  assert(!c.get(2).has_value() && !c.erase(2) && c.size() == 3);
  assert((c.lruOrder() == std::vector<int>{0, 1, 3}));
  c.erase(0); c.put(9, 81);
  assert((c.lruOrder() == std::vector<int>{1, 3, 9}) && c.get(9).value() == 81);
  c.put(10, 100);  // evicts 1, must not touch 3 or 9
  assert(!c.get(1).has_value() && c.get(3).value() == 9 && c.get(9).value() == 81);
}

static void testConcurrentAccess() {
  constexpr std::size_t kThreads = 4, kIters = 5000, kKeys = 64, kCap = 32;
  LRUCache<int, int> c(kCap);
  std::vector<std::thread> threads;
  threads.reserve(kThreads);
  for (std::size_t t = 0; t < kThreads; ++t) {
    threads.emplace_back([&c, t] {
      std::mt19937 rng(1234u + static_cast<unsigned>(t));
      for (std::size_t i = 0; i < kIters; ++i) {
        const int key = static_cast<int>(rng() % kKeys);
        switch (rng() % 4) {
          case 0: case 1: c.put(key, key * 100 + static_cast<int>(i)); break;
          case 2: (void)c.get(key); break;
          default: (void)c.erase(key); break;
        }
      }
    });
  }
  for (auto& th : threads) th.join();
  assert(c.size() <= kCap && c.lruOrder().size() == c.size());
  c.put(4242, 42);
  assert(c.get(4242).value() == 42);
}

int main() {
  testEvictionOrder();
  testUpdateExistingKey();
  testErase();
  testConcurrentAccess();
  return 0;
}
