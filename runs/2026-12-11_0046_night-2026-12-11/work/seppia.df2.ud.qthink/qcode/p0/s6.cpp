#include <cassert>
#include <cstddef>
#include <iostream>
#include <list>
#include <mutex>
#include <numeric>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Thread-safe LRU cache: entries_.front() is the most recently used entry,
// entries_.back() is the next eviction candidate.
template <typename K, typename V>
class LRUCache {
 public:
  explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

  std::optional<V> get(const K& key) {              // nullopt on a miss
    std::lock_guard<std::mutex> lock(mu_);
    auto it = map_.find(key);
    if (it == map_.end()) { ++misses_; return std::nullopt; }
    entries_.splice(entries_.begin(), entries_, it->second);  // refresh recency
    ++hits_;
    return it->second->second;
  }

  void put(const K& key, V value) {                 // insert or overwrite
    if (capacity_ == 0) return;
    std::lock_guard<std::mutex> lock(mu_);
    if (auto it = map_.find(key); it != map_.end()) {
      it->second->second = std::move(value);
      entries_.splice(entries_.begin(), entries_, it->second);
      return;
    }
    if (entries_.size() >= capacity_) {             // evict least recently used
      map_.erase(std::prev(entries_.end())->first);
      entries_.pop_back();
      ++evictions_;
    }
    entries_.emplace_front(key, std::move(value));
    map_.emplace(key, entries_.begin());
  }

  bool erase(const K& key) {                        // true if the key existed
    std::lock_guard<std::mutex> lock(mu_);
    auto it = map_.find(key);
    if (it == map_.end()) return false;
    entries_.erase(it->second);
    map_.erase(it);
    return true;
  }

  std::size_t size() const { std::lock_guard<std::mutex> l(mu_); return map_.size(); }
  std::size_t capacity() const { return capacity_; }
  std::size_t hits() const { std::lock_guard<std::mutex> l(mu_); return hits_; }
  std::size_t misses() const { std::lock_guard<std::mutex> l(mu_); return misses_; }
  std::size_t evictions() const { std::lock_guard<std::mutex> l(mu_); return evictions_; }

  std::vector<K> keysMRUFirst() const {             // test helper: recency order
    std::lock_guard<std::mutex> lock(mu_);
    std::vector<K> keys;
    keys.reserve(entries_.size());
    for (const auto& e : entries_) keys.push_back(e.first);
    return keys;
  }

 private:
  using Entry = std::pair<K, V>;
  std::size_t capacity_;
  mutable std::mutex mu_;
  std::list<Entry> entries_;
  std::unordered_map<K, typename std::list<Entry>::iterator> map_;
  mutable std::size_t hits_ = 0, misses_ = 0, evictions_ = 0;
};

static void testEvictionOrder() {
  LRUCache<int, std::string> c(3);
  c.put(1, "one"); c.put(2, "two"); c.put(3, "three");
  assert((c.keysMRUFirst() == std::vector<int>({3, 2, 1})));
  auto v = c.get(1);
  assert(v.has_value() && *v == "one");
  assert((c.keysMRUFirst() == std::vector<int>({1, 3, 2})));  // get refreshes key 1
  c.put(4, "four");                                           // evicts LRU key 2
  assert((c.keysMRUFirst() == std::vector<int>({4, 1, 3})));
  assert(!c.get(2).has_value() && c.get(1).has_value());
  assert(c.get(3).has_value() && c.get(4).has_value() && c.size() == 3);
  c.put(5, "five");                                           // current LRU is key 1
  assert((c.keysMRUFirst() == std::vector<int>({5, 4, 3})));
  assert(!c.get(1).has_value() && c.evictions() == 2);
}

static void testUpdateExistingKey() {
  LRUCache<int, int> c(2);
  c.put(1, 10); c.put(2, 20);
  c.put(1, 11);                                       // overwrite in place
  assert(c.size() == 2 && c.evictions() == 0);
  assert((c.keysMRUFirst() == std::vector<int>({1, 2})));
  assert(*c.get(1) == 11);
  c.put(3, 30);                                       // evicts LRU key 2
  assert(!c.get(2).has_value() && c.get(1).has_value() && c.get(3).has_value());
  assert(c.size() == 2 && c.evictions() == 1);
}

static void testErase() {
  LRUCache<std::string, int> c(3);
  c.put("a", 1); c.put("b", 2); c.put("c", 3);
  assert(!c.erase("missing"));
  assert(c.erase("b") && !c.erase("b"));              // second erase is a no-op
  assert(c.size() == 2 && !c.get("b").has_value());
  assert((c.keysMRUFirst() == std::vector<std::string>({"a", "c"})));
  c.put("d", 4); c.put("e", 5);                       // key "c" is now LRU
  assert(!c.get("c").has_value());
  assert(c.get("a").has_value() && c.get("d").has_value() && c.get("e").has_value());
  assert(c.erase("a"));                               // erase, then re-insert
  c.put("a", 10);
  assert(*c.get("a") == 10 && c.size() == 3);
}

static void testCapacityEdgeCases() {
  LRUCache<int, int> zero(0);
  zero.put(1, 1);
  assert(zero.size() == 0 && !zero.get(1).has_value());
  LRUCache<int, int> one(1);
  one.put(1, 1); one.put(2, 2);
  assert(one.size() == 1 && !one.get(1).has_value() && *one.get(2) == 2);
  one.put(1, 10); one.put(1, 20);                     // evict key 2, then overwrite key 1
  assert(one.size() == 1 && *one.get(1) == 20 && one.evictions() == 2);
}

static void testConcurrentAccess() {
  constexpr std::size_t T = 4, per = 250;
  LRUCache<int, int> big(T * per);
  std::vector<std::thread> workers;
  for (std::size_t t = 0; t < T; ++t)
    workers.emplace_back([&, t] {
      for (std::size_t i = 0; i < per; ++i)
        big.put(static_cast<int>(t * per + i), static_cast<int>(i));
      for (std::size_t i = 0; i < per; ++i) {   // disjoint keys: nothing is evicted
        auto v = big.get(static_cast<int>(t * per + i));
        assert(v.has_value() && *v == static_cast<int>(i));
      }
    });
  for (auto& w : workers) w.join();
  assert(big.size() == T * per && big.evictions() == 0);
  assert(big.hits() == T * per && big.misses() == 0);

  LRUCache<int, int> hot(50);                    // capacity smaller than key space
  std::vector<std::size_t> gets(T, 0);
  std::vector<std::thread> hammers;
  for (std::size_t t = 0; t < T; ++t)
    hammers.emplace_back([&, t] {
      std::size_t s = 0x9e3779b97f4a7c15ull * (t + 1);
      std::size_t n = 0;
      for (int step = 0; step < 20000; ++step) {
        s = s * 6364136223846793005ull + 1442695040888963407ull;
        const int key = static_cast<int>((s >> 33) % 120);
        switch ((s >> 7) % 3) {
          case 0: hot.put(key, key * 2); break;
          case 1: hot.get(key); ++n; break;
          default: hot.erase(key); break;
        }
      }
      gets[t] = n;
    });
  for (auto& w : hammers) w.join();
  const std::size_t totalGets = std::accumulate(gets.begin(), gets.end(), std::size_t{0});
  assert(hot.size() <= hot.capacity());
  assert(hot.hits() + hot.misses() == totalGets);
  hot.put(999, 1);
  assert(*hot.get(999) == 1 && hot.size() <= hot.capacity());
}

int main() {
  testEvictionOrder();
  testUpdateExistingKey();
  testErase();
  testCapacityEdgeCases();
  testConcurrentAccess();
  std::cout << "All LRU cache tests passed.\n";
  return 0;
}
