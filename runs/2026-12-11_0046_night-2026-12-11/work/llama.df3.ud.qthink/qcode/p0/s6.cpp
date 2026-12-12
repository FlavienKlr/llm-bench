#include <atomic>
#include <cassert>
#include <cstddef>
#include <cstdio>
#include <list>
#include <mutex>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Thread-safe fixed-capacity LRU cache.
// items_ holds the (key, value) pairs with the most recently used entry at the front;
// idx_ maps each key to its list iterator, so get/put/erase are all O(1).
template <typename Key, typename Value>
class LruCache {
public:
  using List = std::list<std::pair<Key, Value>>;

  explicit LruCache(std::size_t capacity) : capacity_(capacity) {
    if (capacity == 0) throw std::invalid_argument("LruCache: capacity must be > 0");
  }
  LruCache(const LruCache&) = delete;
  LruCache& operator=(const LruCache&) = delete;

  std::optional<Value> get(const Key& key) {   // refreshes recency
    std::lock_guard<std::mutex> lk(m_);
    auto it = idx_.find(key);
    if (it == idx_.end()) return std::nullopt;
    items_.splice(items_.begin(), items_, it->second);
    return it->second->second;
  }

  std::optional<Value> put(const Key& key, const Value& value) {  // returns evicted value
    std::lock_guard<std::mutex> lk(m_);
    auto it = idx_.find(key);
    if (it != idx_.end()) {
      it->second->second = value;
      items_.splice(items_.begin(), items_, it->second);
      return std::nullopt;
    }
    std::optional<Value> evicted;
    if (items_.size() >= capacity_) {
      evicted = items_.back().second;
      idx_.erase(items_.back().first);
      items_.pop_back();
    }
    items_.emplace_front(key, value);
    idx_.emplace(key, items_.begin());
    return evicted;
  }

  bool contains(const Key& key) const {   // does not disturb recency
    std::lock_guard<std::mutex> lk(m_);
    return idx_.find(key) != idx_.end();
  }

  bool erase(const Key& key) {
    std::lock_guard<std::mutex> lk(m_);
    auto it = idx_.find(key);
    if (it == idx_.end()) return false;
    items_.erase(it->second);
    idx_.erase(it);
    return true;
  }

  std::size_t size() const { std::lock_guard<std::mutex> lk(m_); return idx_.size(); }
  std::size_t capacity() const noexcept { return capacity_; }
  bool empty() const { return size() == 0; }
  void clear() { std::lock_guard<std::mutex> lk(m_); items_.clear(); idx_.clear(); }
  std::vector<Key> mruOrder() const {   // test hook: most recently used first
    std::lock_guard<std::mutex> lk(m_);
    std::vector<Key> out;
    out.reserve(items_.size());
    for (const auto& kv : items_) out.push_back(kv.first);
    return out;
  }

private:
  mutable std::mutex m_;
  std::size_t capacity_;
  List items_;
  std::unordered_map<Key, typename List::iterator> idx_;
};

static void testEvictionOrder() {
  LruCache<int, std::string> c(3);
  assert(c.empty());
  assert(!c.put(1, "one").has_value());
  c.put(2, "two");
  c.put(3, "three");
  assert(c.size() == 3 && c.mruOrder() == std::vector<int>({3, 2, 1}));
  assert(c.get(1).value() == "one");                     // 1 becomes MRU
  assert(c.mruOrder() == std::vector<int>({1, 3, 2}));
  auto ev = c.put(4, "four");                            // 2 is now the victim
  assert(ev.has_value() && *ev == "two" && !c.contains(2));
  assert(c.contains(1) && c.contains(3) && c.contains(4));
  c.put(5, "five");                                      // evicts 3
  assert(c.mruOrder() == std::vector<int>({5, 4, 1}) && !c.contains(3));
  assert(c.get(1).value() == "one" && c.get(4).value() == "four");
  LruCache<int, int> one(1);
  one.put(10, 100);
  assert(one.put(11, 110).value() == 100 && one.size() == 1);
  assert(!one.contains(10) && one.get(11).value() == 110);
}

static void testUpdateExistingKey() {
  LruCache<int, int> c(2);
  c.put(1, 100);
  c.put(2, 200);
  assert(c.put(1, 111) == std::nullopt);   // in-place update, nothing evicted
  assert(c.size() == 2 && c.get(1).value() == 111 && c.get(2).value() == 200);
  c.put(1, 222);                           // updating refreshes recency...
  auto ev = c.put(3, 300);                 // ...so 2 is evicted next
  assert(ev.has_value() && *ev == 200 && !c.contains(2));
  assert(c.get(1).value() == 222 && c.get(3).value() == 300);
}

static void testErase() {
  LruCache<std::string, int> c(3);
  c.put("a", 1); c.put("b", 2); c.put("c", 3);
  assert(!c.erase("zz") && c.erase("b") && !c.erase("b"));
  assert(c.size() == 2 && !c.contains("b"));
  assert(c.mruOrder() == std::vector<std::string>({"c", "a"}));
  assert(!c.put("b", 20).has_value() && c.get("b").value() == 20);
  auto ev = c.put("d", 4);                 // "a" is now the LRU entry
  assert(ev.has_value() && *ev == 1 && !c.contains("a"));
  c.clear();
  assert(c.size() == 0 && c.empty() && !c.get("d").has_value());
}

static void testCapacityBound() {
  LruCache<int, int> c(8);
  for (int i = 0; i < 100; ++i) assert(c.put(i, i * i).has_value() == (i >= 8));
  assert(c.size() == 8);
  for (int i = 0; i < 92; ++i) assert(!c.contains(i));
  for (int i = 92; i < 100; ++i) assert(c.get(i).value() == i * i);
}

static void testConcurrentReadWrite() {
  constexpr int kThreads = 4, kIters = 20000;
  LruCache<int, int> cache(64);
  std::atomic<unsigned long long> hits{0}, misses{0}, ops{0};
  std::vector<std::thread> pool;
  pool.reserve(kThreads);
  for (int t = 0; t < kThreads; ++t)
    pool.emplace_back([&cache, &hits, &misses, &ops, &kIters, t] {
      std::mt19937 rng(0x9E3779B9u + static_cast<unsigned>(t));
      for (int i = 0; i < kIters; ++i) {
        const int key = static_cast<int>(rng() % 300);
        switch (rng() % 3) {
          case 0: cache.put(key, key + t); break;
          case 1: hits += cache.get(key).has_value(); break;
          default: misses += !cache.get(key).has_value(); cache.erase(key); break;
        }
        ++ops;
      }
    });
  for (auto& th : pool) th.join();
  assert(cache.size() <= cache.capacity());
  assert(ops.load() == static_cast<unsigned long long>(kThreads) * kIters);
  assert(hits.load() + misses.load() > 0);
  for (int k = 0; k < 300; ++k) assert(cache.contains(k) == cache.get(k).has_value());
}

static void testConcurrentDisjointKeys() {
  constexpr int kThreads = 4, kPer = 500;
  LruCache<int, int> cache(kThreads * kPer);
  std::vector<std::thread> pool;
  for (int t = 0; t < kThreads; ++t)
    pool.emplace_back([&cache, &kPer, t] {
      for (int i = 0; i < kPer; ++i) cache.put(t * kPer + i, t * 100000 + i);
    });
  for (auto& th : pool) th.join();
  assert(cache.size() == static_cast<std::size_t>(kThreads * kPer));
  for (int t = 0; t < kThreads; ++t)
    for (int i = 0; i < kPer; ++i)
      assert(cache.get(t * kPer + i).value() == t * 100000 + i);
}

int main() {
  testEvictionOrder();
  testUpdateExistingKey();
  testErase();
  testCapacityBound();
  testConcurrentReadWrite();
  testConcurrentDisjointKeys();
  std::puts("All LruCache tests passed.");
  return 0;
}
