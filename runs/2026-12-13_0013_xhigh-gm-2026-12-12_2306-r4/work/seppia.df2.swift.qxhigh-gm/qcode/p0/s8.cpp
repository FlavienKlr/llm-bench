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

namespace lru {

template <typename K, typename V>
class Cache {
 public:
  explicit Cache(std::size_t capacity) : capacity_(capacity) {}

  bool get(const K& key, V& out) {
    std::lock_guard<std::mutex> lk(mu_);
    auto it = index_.find(key);
    if (it == index_.end()) return false;
    items_.splice(items_.begin(), items_, it->second);  // mark most recently used
    out = it->second->second;
    return true;
  }

  void put(const K& key, const V& value) {
    if (capacity_ == 0) return;
    std::lock_guard<std::mutex> lk(mu_);
    auto it = index_.find(key);
    if (it != index_.end()) {  // update existing key, do not change size
      it->second->second = value;
      items_.splice(items_.begin(), items_, it->second);
      return;
    }
    items_.emplace_front(key, value);
    index_.emplace(key, items_.begin());
    if (items_.size() > capacity_) {  // evict least recently used
      index_.erase(items_.back().first);
      items_.pop_back();
    }
  }

  bool erase(const K& key) {
    std::lock_guard<std::mutex> lk(mu_);
    auto it = index_.find(key);
    if (it == index_.end()) return false;
    items_.erase(it->second);
    index_.erase(it);
    return true;
  }

  std::size_t size() const {
    std::lock_guard<std::mutex> lk(mu_);
    return items_.size();
  }
  bool contains(const K& key) const {
    std::lock_guard<std::mutex> lk(mu_);
    return index_.find(key) != index_.end();
  }
  std::vector<K> keys() const {  // most recently used first
    std::lock_guard<std::mutex> lk(mu_);
    std::vector<K> out;
    out.reserve(items_.size());
    for (const auto& kv : items_) out.push_back(kv.first);
    return out;
  }

 private:
  using Item = std::pair<K, V>;
  using ListIt = typename std::list<Item>::iterator;
  mutable std::mutex mu_;
  std::size_t capacity_;
  std::list<Item> items_;
  std::unordered_map<K, ListIt> index_;
};

}  // namespace lru

namespace {

void testEvictionOrder() {
  lru::Cache<int, int> c(2);
  int v = 0;
  c.put(1, 10);
  c.put(2, 20);
  assert(c.size() == 2);
  assert(c.get(1, v) && v == 10);  // 1 becomes MRU, 2 becomes LRU
  c.put(3, 30);                    // must evict 2
  assert(!c.contains(2) && c.size() == 2);
  std::vector<int> k = c.keys();
  assert(k.size() == 2 && k.front() == 3 && k.back() == 1);
  assert(c.get(1, v) && v == 10);
  c.put(4, 40);                    // 1 is now LRU -> evicted
  assert(!c.contains(1) && c.contains(3) && c.contains(4));
}

void testUpdateExistingKey() {
  lru::Cache<int, int> c(2);
  int v = 0;
  c.put(1, 10);
  c.put(2, 20);
  c.put(1, 11);  // update: no eviction, refreshes recency
  assert(c.size() == 2);
  assert(c.get(1, v) && v == 11);
  c.put(3, 30);  // 2 was least recently used
  assert(!c.contains(2) && c.contains(1) && c.contains(3));
  assert(c.get(1, v) && v == 11 && c.get(3, v) && v == 30);
}

void testErase() {
  lru::Cache<int, int> c(3);
  int v = 0;
  c.put(1, 1); c.put(2, 2); c.put(3, 3);
  assert(c.erase(2) && !c.erase(2) && !c.contains(2));
  assert(c.size() == 2 && c.get(1, v) && v == 1 && c.get(3, v) && v == 3);
  c.erase(99);  // absent key
  c.put(4, 4);  // evict LRU (1), erase must not disturb bookkeeping
  assert(c.size() == 3 && !c.contains(1));
}

void testZeroCapacity() {
  lru::Cache<int, int> c(0);
  int v = 7;
  c.put(1, 1);
  assert(c.size() == 0 && !c.get(1, v) && !c.erase(1));
}

void testConcurrent() {
  const std::size_t cap = 64;
  const int threads = 4, ops = 4000;
  lru::Cache<int, int> c(cap);
  std::atomic<int> hits{0};
  std::vector<std::thread> pool;
  for (int t = 0; t < threads; ++t) {
    pool.emplace_back([&c, &hits, t] {
      std::mt19937 rng(1234u + static_cast<unsigned>(t));
      for (int i = 0; i < ops; ++i) {
        const int key = static_cast<int>(rng() % (cap * 3));
        switch (rng() % 3) {
          case 0: c.erase(key); break;
          case 1: { int v = -1; if (c.get(key, v)) hits++; } break;
          default: c.put(key, key * 10); break;
        }
      }
    });
  }
  for (auto& th : pool) th.join();
  assert(c.size() <= cap && hits > 0);
  for (int key : c.keys()) {  // index/list stay consistent; values stay intact
    int v = -1;
    assert(c.get(key, v) && v == key * 10);
  }
}

}  // namespace

int main() {
  testEvictionOrder();
  testUpdateExistingKey();
  testErase();
  testZeroCapacity();
  testConcurrent();
  return 0;
}
