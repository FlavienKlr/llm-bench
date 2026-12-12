// Thread-safe LRU cache with unit tests (C++17).
#include <atomic>
#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <random>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <class K, class V>
class LruCache {
 public:
  explicit LruCache(std::size_t capacity) : cap_(capacity) { assert(capacity > 0); }

  // Copies the value into *out and marks `key` most-recently-used.
  bool get(const K& key, V& out) {
    std::lock_guard<std::mutex> lock(m_);
    auto it = index_.find(key);
    if (it == index_.end()) return false;
    order_.splice(order_.begin(), order_, it->second);  // O(1) recency bump
    out = it->second->second;
    return true;
  }

  bool contains(const K& key) {
    std::lock_guard<std::mutex> lock(m_);
    return index_.find(key) != index_.end();
  }

  // Inserts or updates `key`; evicts the least-recently-used entry if over capacity.
  void put(const K& key, const V& value) {
    std::lock_guard<std::mutex> lock(m_);
    if (auto it = index_.find(key); it != index_.end()) {
      it->second->second = value;
      order_.splice(order_.begin(), order_, it->second);
      return;
    }
    order_.push_front(Entry{key, value});
    index_[key] = order_.begin();
    if (order_.size() > cap_) {
      index_.erase(order_.back().first);
      order_.pop_back();
    }
  }

  bool erase(const K& key) {
    std::lock_guard<std::mutex> lock(m_);
    auto it = index_.find(key);
    if (it == index_.end()) return false;
    order_.erase(it->second);
    index_.erase(it);
    return true;
  }

  std::size_t size() const {
    std::lock_guard<std::mutex> lock(m_);
    return index_.size();
  }
  bool empty() const { return size() == 0; }

  // Diagnostic snapshot: keys ordered most-recently-used first.
  std::vector<K> order_mru_first() const {
    std::lock_guard<std::mutex> lock(m_);
    std::vector<K> out;
    out.reserve(order_.size());
    for (const auto& e : order_) out.push_back(e.first);
    return out;
  }

 private:
  using Entry = std::pair<K, V>;
  using Node = typename std::list<Entry>::iterator;
  std::size_t cap_;
  mutable std::mutex m_;  // guards both containers
  std::list<Entry> order_;  // front = MRU, back = LRU
  std::unordered_map<K, Node> index_;
};

int main() {
  // --- eviction order ---
  LruCache<int, int> c(2);
  assert(c.empty());
  int v = 0;
  c.put(1, 10);
  c.put(2, 20);
  assert(c.size() == 2);
  assert((c.order_mru_first() == std::vector<int>{2, 1}));
  assert(c.get(1, v) && v == 10);  // 1 becomes MRU
  assert((c.order_mru_first() == std::vector<int>{1, 2}));
  c.put(3, 30);  // over capacity -> evicts LRU key 2
  assert(c.size() == 2);
  assert(!c.get(2, v) && !c.contains(2));
  assert((c.order_mru_first() == std::vector<int>{3, 1}));

  // --- update of an existing key: no growth, recency refreshed ---
  c.put(1, 11);
  assert(c.size() == 2);
  assert(c.get(1, v) && v == 11);
  assert((c.order_mru_first() == std::vector<int>{1, 3}));

  // --- capacity 1 keeps only the newest entry ---
  LruCache<int, int> one(1);
  one.put(7, 70);
  one.put(7, 71);
  one.put(8, 80);
  assert(one.size() == 1);
  assert(!one.contains(7) && one.get(8, v) && v == 80);

  // --- erase ---
  assert(c.erase(3));
  assert(!c.erase(3));
  assert(c.size() == 1);
  assert(c.get(1, v) && v == 11);

  // --- concurrent access from 4 threads ---
  constexpr int kThreads = 4;
  constexpr int kOps = 20000;
  constexpr std::size_t kCap = 64;
  LruCache<int, int> shared(kCap);
  std::atomic<long> gets{0}, hits{0}, misses{0};
  std::vector<std::thread> pool;
  pool.reserve(kThreads);
  for (int t = 0; t < kThreads; ++t) {
    pool.emplace_back([&shared, &gets, &hits, &misses, t] {
      std::mt19937 rng(0xC0FFEEu + static_cast<unsigned>(t));
      for (int i = 0; i < kOps; ++i) {
        const int key = static_cast<int>(rng() % 300);
        switch (rng() % 4) {
          case 0:
          case 1: {
            int out = 0;
            ++gets;
            if (shared.get(key, out)) {
              assert(out == key * 2);  // canonical value invariant
              ++hits;
            } else {
              ++misses;
            }
            break;
          }
          case 2: shared.put(key, key * 2); break;
          default: shared.erase(key); break;
        }
      }
    });
  }
  for (auto& th : pool) th.join();

  assert(shared.size() <= kCap && shared.size() > 0);
  assert(gets.load() > 0 && hits.load() > 0);
  assert(hits.load() + misses.load() == gets.load());
  for (int key : shared.order_mru_first()) {
    int out = 0;
    assert(shared.get(key, out) && out == key * 2);
  }
  return 0;
}
