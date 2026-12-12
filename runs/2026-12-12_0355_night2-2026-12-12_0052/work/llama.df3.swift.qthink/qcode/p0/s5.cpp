// Thread-safe LRU cache (C++17) with self-tests.
#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename K, typename V>
class LruCache {
 public:
  explicit LruCache(std::size_t capacity) : cap_(capacity) { assert(capacity > 0); }

  void put(const K& key, const V& value) {
    std::lock_guard<std::mutex> lock(mu_);
    auto it = index_.find(key);
    if (it != index_.end()) {  // existing key: update value, refresh recency
      it->second->second = value;
      items_.splice(items_.begin(), items_, it->second);
      return;
    }
    while (index_.size() >= cap_) {  // evict least recently used (list back)
      index_.erase(items_.back().first);
      items_.pop_back();
    }
    items_.push_front(Entry{key, value});
    index_.emplace(key, items_.begin());
  }

  std::optional<V> get(const K& key) {
    std::lock_guard<std::mutex> lock(mu_);
    auto it = index_.find(key);
    if (it == index_.end()) return std::nullopt;
    items_.splice(items_.begin(), items_, it->second);  // now most recently used
    return it->second->second;
  }

  bool erase(const K& key) {
    std::lock_guard<std::mutex> lock(mu_);
    auto it = index_.find(key);
    if (it == index_.end()) return false;
    items_.erase(it->second);
    index_.erase(it);
    return true;
  }

  std::size_t size() const {
    std::lock_guard<std::mutex> lock(mu_);
    return index_.size();
  }

  std::vector<K> lruFirst() const {  // least-recently-used first (test helper)
    std::lock_guard<std::mutex> lock(mu_);
    std::vector<K> out;
    out.reserve(items_.size());
    for (auto it = items_.rbegin(); it != items_.rend(); ++it) out.push_back(it->first);
    return out;
  }

 private:
  using Entry = std::pair<K, V>;
  using ListIt = typename std::list<Entry>::iterator;
  std::size_t cap_;
  mutable std::mutex mu_;
  std::list<Entry> items_;                        // front == most recently used
  std::unordered_map<K, ListIt> index_;
};

static void testBasicAndTiny() {
  LruCache<int, std::string> c(2);
  assert(!c.get(7).has_value());
  c.put(1, "a");
  assert(c.get(1).value() == "a" && c.size() == 1);
  c.put(2, "b");
  c.put(3, "c");                                  // capacity 2 -> evicts key 1
  assert(!c.get(1).has_value() && c.size() == 2);
  LruCache<std::string, int> s(1);
  s.put("x", 1);
  s.put("y", 2);
  assert(!s.get("x").has_value() && s.get("y").value() == 2);
}

static void testEvictionOrder() {
  LruCache<int, int> c(3);
  c.put(1, 1); c.put(2, 2); c.put(3, 3);
  assert((c.lruFirst() == std::vector<int>{1, 2, 3}));
  c.get(1);                                      // 1 becomes most recent
  assert((c.lruFirst() == std::vector<int>{2, 3, 1}));
  c.put(4, 4);                                   // evicts LRU key 2
  assert(!c.get(2).has_value() && c.size() == 3);
  assert(c.get(3).value() == 3 && c.get(1).value() == 1 && c.get(4).value() == 4);
}

static void testUpdateExistingKey() {
  LruCache<int, int> c(3);
  c.put(1, 10); c.put(2, 20); c.put(3, 30);
  c.put(1, 11);                                  // update: no growth, recency refreshed
  assert(c.size() == 3);
  assert(c.get(1).value() == 11);
  c.put(4, 40);                                  // LRU is now 2
  assert(!c.get(2).has_value() && c.size() == 3);
  assert((c.lruFirst() == std::vector<int>{3, 1, 4}));
}

static void testErase() {
  LruCache<int, int> c(3);
  c.put(1, 1); c.put(2, 2); c.put(3, 3);
  assert(c.erase(2) && !c.erase(2));
  assert(!c.get(2).has_value() && c.size() == 2);
  c.put(4, 4);                                   // evicts 1
  assert(!c.get(1).has_value() && c.get(3).has_value() && c.get(4).has_value());
}

static void testConcurrent() {
  constexpr int kT = 4, kN = 5000;
  LruCache<int, int> big(static_cast<std::size_t>(kT) * kN + 8);  // room for all keys
  big.put(-1, -1);                                              // shared key, read by all
  std::vector<char> erased(static_cast<std::size_t>(kT) * kN, 0);
  std::vector<std::thread> pool;
  for (int t = 0; t < kT; ++t) {
    pool.emplace_back([&, t] {
      for (int i = 0; i < kN; ++i) {
        int key = t * kN + i;
        big.put(key, i);
        assert(big.get(key).value() == i);
        assert(big.get(-1).value() == -1);
        if (i % 7 == 0) {
          assert(big.erase(key));
          erased[key] = 1;
          assert(!big.get(key).has_value());
        }
      }
    });
  }
  for (auto& th : pool) th.join();
  std::size_t kept = 0;
  for (std::size_t k = 0; k < erased.size(); ++k) {
    auto v = big.get(static_cast<int>(k));
    if (erased[k]) { assert(!v.has_value()); }
    else { assert(v.has_value() && v.value() == static_cast<int>(k % kN)); ++kept; }
  }
  assert(big.size() == kept);

  LruCache<int, int> small(32);                    // concurrent eviction stress
  std::vector<std::thread> stress;
  for (int t = 0; t < kT; ++t) {
    stress.emplace_back([&, t] {
      for (int i = 0; i < 2000; ++i) {
        small.put(t * 100 + i % 50, i);
        (void)small.get(t * 100 + (i + 1) % 50);
        if (i % 11 == 0) (void)small.erase(t * 100 + i % 50);
      }
    });
  }
  for (auto& th : stress) th.join();
  assert(small.size() <= 32);
}

int main() {
  testBasicAndTiny();
  testEvictionOrder();
  testUpdateExistingKey();
  testErase();
  testConcurrent();
  return 0;
}
