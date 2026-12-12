// Thread-safe LRU cache — C++17. Build: g++ -std=c++17 -pthread -O2 lru.cpp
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
#include <atomic>

template <typename K, typename V>
class LruCache {
  struct Entry { K k; V v; };
  using List = std::list<Entry>;
  using It = typename List::iterator;

public:
  explicit LruCache(std::size_t capacity) : cap_(capacity) {}
  LruCache(const LruCache&) = delete;
  LruCache& operator=(const LruCache&) = delete;

  // Returns false if absent; on hit copies the value and marks key most-recently-used.
  bool get(const K& key, V& out) {
    std::lock_guard<std::mutex> lk(mx_);
    auto f = idx_.find(key);
    if (f == idx_.end()) return false;
    list_.splice(list_.begin(), list_, f->second);
    out = f->second->v;
    return true;
  }

  bool contains(const K& key) {
    std::lock_guard<std::mutex> lk(mx_);
    return idx_.find(key) != idx_.end();
  }

  void put(const K& key, const V& value) {
    std::lock_guard<std::mutex> lk(mx_);
    if (auto f = idx_.find(key); f != idx_.end()) {  // update existing key, refresh recency
      f->second->v = value;
      list_.splice(list_.begin(), list_, f->second);
      return;
    }
    if (cap_ == 0) return;                           // zero capacity stores nothing
    while (list_.size() >= cap_) {                   // evict least recently used (back)
      idx_.erase(list_.back().k);
      list_.pop_back();
    }
    list_.push_front(Entry{key, value});
    idx_.emplace(key, list_.begin());
  }

  bool erase(const K& key) {
    std::lock_guard<std::mutex> lk(mx_);
    auto f = idx_.find(key);
    if (f == idx_.end()) return false;
    list_.erase(f->second);
    idx_.erase(f);
    return true;
  }

  std::size_t size() const { std::lock_guard<std::mutex> lk(mx_); return list_.size(); }
  std::size_t capacity() const { return cap_; }

  std::vector<K> order() const {  // most-recently-used first (test helper)
    std::lock_guard<std::mutex> lk(mx_);
    std::vector<K> out; out.reserve(list_.size());
    for (const Entry& e : list_) out.push_back(e.k);
    return out;
  }

  bool consistent() const {  // internal-invariant check used by the concurrency test
    std::lock_guard<std::mutex> lk(mx_);
    if (idx_.size() != list_.size()) return false;
    for (auto it = list_.begin(); it != list_.end(); ++it) {
      auto f = idx_.find(it->k);
      if (f == idx_.end() || f->second != it) return false;
    }
    return true;
  }

private:
  mutable std::mutex mx_;
  std::size_t cap_;
  List list_;                        // front = MRU, back = LRU
  std::unordered_map<K, It> idx_;    // list iterators stay valid across splice/erase
};

int main() {
  int v = 0;

  {  // basic get/put plus eviction order
    LruCache<int, int> c(3);
    assert(c.capacity() == 3 && c.size() == 0);
    c.put(1, 10); c.put(2, 20); c.put(3, 30);
    assert(c.size() == 3 && c.get(1, v) && v == 10);
    assert(!c.get(99, v));
    c.put(4, 40);                              // 2 was LRU -> evicted
    assert(!c.contains(2) && c.size() == 3);
    assert((c.order() == std::vector<int>{4, 3, 1}));
  }

  {  // updating an existing key refreshes its recency
    LruCache<int, int> u(3);
    u.put(1, 1); u.put(2, 2); u.put(3, 3);
    assert(u.get(2, v) && v == 2);
    u.put(1, 100); u.put(4, 4);                // 3 is LRU -> evicted
    assert(u.contains(1) && u.contains(2) && u.contains(4) && !u.contains(3));
    assert(u.get(1, v) && v == 100 && u.size() == 3);
    assert((u.order() == std::vector<int>{4, 1, 2}));
  }

  {  // erase
    LruCache<int, int> e(2);
    e.put(1, 1); e.put(2, 2);
    assert(e.erase(1) && !e.erase(1) && e.size() == 1);
    e.put(3, 3);
    assert(e.get(2, v) && v == 2);
    e.put(4, 4);                               // 3 is LRU -> evicted
    assert(e.contains(2) && e.contains(4) && !e.contains(3));
  }

  {  // sequential fill keeps the newest `capacity` keys
    LruCache<int, int> c(5);
    for (int i = 1; i <= 20; ++i) c.put(i, i * i);
    assert(c.size() == 5 && (c.order() == std::vector<int>{20, 19, 18, 17, 16}));
    for (int i = 1; i <= 20; ++i) assert(c.contains(i) == (i > 15));
  }

  {  // zero capacity and in-place overwrite do not grow the cache
    LruCache<int, int> z(0);
    z.put(1, 1);
    assert(z.size() == 0 && !z.contains(1) && !z.erase(1));
    LruCache<std::string, int> s(2);
    s.put("a", 1); s.put("a", 2);
    assert(s.size() == 1 && s.get("a", v) && v == 2);
  }

  {  // concurrent access from 4 threads
    constexpr std::size_t kCap = 50, kIters = 2000;
    LruCache<int, int> cc(kCap);
    std::atomic<long> hits{0};
    std::vector<std::thread> ts;
    for (int t = 0; t < 4; ++t)
      ts.emplace_back([&cc, &hits, t] {
        std::mt19937 rng(1234u + static_cast<unsigned>(t));
        for (int i = 0; i < kIters; ++i) {
          const int k = static_cast<int>(rng() % 100);
          switch (rng() % 3) {
            case 0: { int x = 0; if (cc.get(k, x)) ++hits; break; }
            case 1: cc.put(k, i); break;
            default: cc.erase(k); break;
          }
          assert(cc.size() <= cc.capacity());
        }
      });
    for (auto& th : ts) th.join();
    assert(cc.consistent() && cc.size() <= kCap && hits.load() > 0);
  }

  return 0;
}
