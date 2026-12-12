#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Thread-safe LRU cache; items_.front() is the most recently used entry.
template <typename K, typename V>
class LRUCache {
 public:
  explicit LRUCache(std::size_t capacity) : cap_(capacity) {}

  bool get(const K& key, V& out) const {
    std::lock_guard<std::mutex> lk(mu_);
    auto it = index_.find(key);
    if (it == index_.end()) return false;
    items_.splice(items_.begin(), items_, it->second);  // refresh recency
    out = it->second->second;
    return true;
  }

  bool contains(const K& key) const {
    std::lock_guard<std::mutex> lk(mu_);
    return index_.find(key) != index_.end();
  }

  void put(const K& key, const V& value) {
    std::lock_guard<std::mutex> lk(mu_);
    if (cap_ == 0) return;
    auto it = index_.find(key);
    if (it != index_.end()) {  // existing key: update and mark as MRU
      it->second->second = value;
      items_.splice(items_.begin(), items_, it->second);
      return;
    }
    if (items_.size() >= cap_) {  // evict least recently used
      index_.erase(items_.back().first);
      items_.pop_back();
    }
    items_.emplace_front(key, value);
    index_.emplace(key, items_.begin());
  }

  bool erase(const K& key) {
    std::lock_guard<std::mutex> lk(mu_);
    auto it = index_.find(key);
    if (it == index_.end()) return false;
    items_.erase(it->second);
    index_.erase(it);
    return true;
  }

  void clear() { std::lock_guard<std::mutex> lk(mu_); items_.clear(); index_.clear(); }
  std::size_t size() const { std::lock_guard<std::mutex> lk(mu_); return items_.size(); }
  std::size_t capacity() const { return cap_; }

  // Consistency check for tests: index_ and items_ must agree exactly.
  bool invariantOk() const {
    std::lock_guard<std::mutex> lk(mu_);
    if (index_.size() != items_.size() || items_.size() > cap_) return false;
    for (const auto& entry : index_) {
      bool ok = false;
      for (auto it = items_.begin(); it != items_.end(); ++it)
        if (it == entry.second) { ok = (it->first == entry.first); break; }
      if (!ok) return false;
    }
    return true;
  }

 private:
  using Item = std::pair<K, V>;
  mutable std::mutex mu_;
  mutable std::list<Item> items_;  // front = most recently used
  mutable std::unordered_map<K, typename std::list<Item>::iterator> index_;
  std::size_t cap_;
};

static void testBasic() {
  LRUCache<int, int> c(3);
  int v = -1;
  assert(c.size() == 0 && c.capacity() == 3);
  assert(!c.get(1, v));
  c.put(1, 10); c.put(2, 20); c.put(3, 30);
  assert(c.size() == 3);
  assert(c.get(1, v) && v == 10);
  assert(c.get(3, v) && v == 30);
  assert(!c.get(4, v));
  LRUCache<std::string, int> s(2);
  s.put("a", 1); s.put("b", 2);
  assert(s.get("b", v) && v == 2 && s.size() == 2);
}

static void testEvictionOrder() {
  LRUCache<int, int> c(3);
  c.put(1, 1); c.put(2, 2); c.put(3, 3);
  c.put(4, 4);  // evicts 1 (least recently used)
  assert(!c.contains(1) && c.contains(2) && c.contains(3) && c.contains(4));
  assert(c.size() == 3);
  c.put(5, 5);  // evicts 2
  assert(!c.contains(2) && c.contains(3) && c.contains(5));
  LRUCache<int, int> d(3);
  int x = 0;
  d.put(1, 1); d.put(2, 2); d.put(3, 3);
  assert(d.get(1, x));  // 1 becomes MRU, so 2 is now the victim
  d.put(4, 4);
  assert(!d.contains(2) && d.contains(1) && d.contains(3) && d.contains(4));
}

static void testUpdateExisting() {
  LRUCache<int, int> c(2);
  int v = 0;
  c.put(1, 1); c.put(2, 2);
  c.put(1, 11);
  assert(c.size() == 2 && c.get(1, v) && v == 11);
  c.put(3, 3);  // 2 was the LRU entry
  assert(!c.contains(2) && c.contains(1) && c.contains(3) && c.size() == 2);
  c.put(1, 111);
  assert(c.size() == 2 && c.get(1, v) && v == 111 && c.invariantOk());
}

static void testEraseAndZeroCapacity() {
  LRUCache<int, int> c(3);
  int v = 0;
  c.put(1, 1); c.put(2, 2); c.put(3, 3);
  assert(!c.erase(99));
  assert(c.erase(2) && c.size() == 2);
  assert(!c.contains(2) && !c.get(2, v));
  assert(c.get(1, v) && c.get(3, v));
  c.put(2, 22);
  assert(c.get(2, v) && v == 22 && c.size() == 3);
  c.put(4, 4);  // 1 is now the LRU entry
  assert(!c.contains(1) && c.contains(2) && c.contains(3) && c.contains(4));
  c.clear();
  assert(c.size() == 0 && !c.contains(3) && c.invariantOk());
  LRUCache<int, int> z(0);
  z.put(1, 1);
  assert(z.size() == 0 && !z.contains(1) && !z.get(1, v));
}

static void testConcurrent() {
  const std::size_t cap = 64, ops = 20000, nthreads = 4;
  LRUCache<int, int> cache(cap);
  std::vector<long long> hits(nthreads, 0);
  std::vector<std::thread> threads;
  for (std::size_t t = 0; t < nthreads; ++t)
    threads.emplace_back([&cache, &hits, t, cap, ops] {
      std::mt19937 rng(1234u + static_cast<unsigned>(t));
      long long local = 0, val = 0;
      for (std::size_t i = 0; i < ops; ++i) {
        const int key = static_cast<int>(rng() % (cap * 3));
        switch (rng() % 4) {
          case 0: case 1: cache.put(key, key * 100); break;
          case 2: { int out = 0; if (cache.get(key, out)) { ++local; val += out; } break; }
          default: cache.erase(key); break;
        }
      }
      hits[t] = local + val / (ops ? ops : 1);  // touch val to avoid warnings
    });
  for (auto& th : threads) th.join();
  long long total = hits[0] + hits[1] + hits[2] + hits[3];
  assert(cache.size() <= cap && cache.invariantOk());
  assert(total > 0);
}

int main() {
  testBasic();
  testEvictionOrder();
  testUpdateExisting();
  testEraseAndZeroCapacity();
  testConcurrent();
  return 0;
}
