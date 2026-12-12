// Thread-safe fixed-capacity LRU cache + assert-based tests (C++17).
// Build: g++ -std=c++17 -O2 -pthread lru_cache.cpp -o lru && ./lru
#include <cassert>
#include <atomic>
#include <cstdio>
#include <cstddef>
#include <initializer_list>
#include <list>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// All state is guarded by one mutex, so an instance is safe to share between
// threads. lst_ front == most recently used, back == next eviction victim.
template <typename Key, typename Value>
class LruCache {
 public:
  using List = std::list<std::pair<Key, Value>>;

  explicit LruCache(std::size_t capacity) : capacity_(capacity) {
    if (capacity == 0) throw std::invalid_argument("LruCache: capacity > 0");
  }
  LruCache(const LruCache&) = delete;
  LruCache& operator=(const LruCache&) = delete;

  // Inserts or updates key, then evicts least recently used entries if needed.
  void put(const Key& key, const Value& value) {
    std::lock_guard<std::mutex> lock(m_);
    if (auto it = idx_.find(key); it != idx_.end()) {   // key already present
      it->second->second = value;                       // overwrite in place
      lst_.splice(lst_.begin(), lst_, it->second);      // mark most recent
      return;
    }
    lst_.emplace_front(key, value);
    idx_.emplace(key, lst_.begin());
    while (lst_.size() > capacity_) {
      idx_.erase(lst_.back().first);
      lst_.pop_back();
    }
  }

  // Returns false on miss; on hit writes the value into `out` and refreshes age.
  bool get(const Key& key, Value& out) {
    std::lock_guard<std::mutex> lock(m_);
    auto it = idx_.find(key);
    if (it == idx_.end()) return false;
    lst_.splice(lst_.begin(), lst_, it->second);
    out = it->second->second;
    return true;
  }

  // Removes a key; false if it was not present.
  bool erase(const Key& key) {
    std::lock_guard<std::mutex> lock(m_);
    auto it = idx_.find(key);
    if (it == idx_.end()) return false;
    lst_.erase(it->second);
    idx_.erase(it);
    return true;
  }

  bool contains(const Key& key) const {
    std::lock_guard<std::mutex> l(m_);
    return idx_.find(key) != idx_.end();
  }
  std::size_t size() const { std::lock_guard<std::mutex> l(m_); return idx_.size(); }
  std::size_t capacity() const { return capacity_; }

  // Test helper: keys from most to least recently used (locked snapshot).
  std::vector<Key> recencyOrder() const {
    std::lock_guard<std::mutex> lock(m_);
    std::vector<Key> out;
    out.reserve(lst_.size());
    for (const auto& kv : lst_) out.push_back(kv.first);
    return out;
  }

 private:
  mutable std::mutex m_;
  std::size_t capacity_;
  List lst_;
  std::unordered_map<Key, typename List::iterator> idx_;
};

using IntCache = LruCache<int, int>;
template <typename T>
static std::vector<T> V(std::initializer_list<T> xs) { return std::vector<T>(xs); }

static void testMissesAndBadCapacity() {
  IntCache c(3); int v = 0;
  assert(c.capacity() == 3 && c.size() == 0);
  assert(!c.get(7, v) && !c.contains(7) && !c.erase(7));
  c.put(1, 10);
  assert(c.size() == 1 && c.contains(1) && c.get(1, v) && v == 10);
  bool threw = false;
  try { IntCache bad(0); } catch (const std::invalid_argument&) { threw = true; }
  assert(threw);
}

static void testEvictionOrder() {
  IntCache c(3); int v = 0;
  c.put(1, 10); c.put(2, 20); c.put(3, 30);            // MRU order: 3,2,1
  assert(c.size() == 3 && c.recencyOrder() == V<int>({3, 2, 1}));
  assert(c.get(1, v) && v == 10);                      // hit refreshes key 1
  assert(c.recencyOrder() == V<int>({1, 3, 2}));
  c.put(4, 40);                                       // over capacity: drops 2
  assert(c.size() == 3 && c.recencyOrder() == V<int>({4, 1, 3}));
  assert(!c.contains(2) && !c.get(2, v));
  c.put(5, 50);                                       // drops 3
  assert(c.recencyOrder() == V<int>({5, 4, 1}) && c.contains(1) && c.contains(4));
}

static void testUpdateExistingKey() {
  IntCache c(3); int v = 0;
  c.put(1, 10); c.put(2, 20); c.put(3, 30);
  c.put(2, 200);                                      // update: size unchanged
  assert(c.size() == 3 && c.get(2, v) && v == 200);
  assert(c.recencyOrder() == V<int>({2, 3, 1}));
  c.put(2, 300);                                      // second update, same key
  assert(c.size() == 3 && c.get(2, v) && v == 300);
  c.put(4, 40);                                       // drops LRU key 1
  assert(!c.contains(1) && c.recencyOrder() == V<int>({4, 2, 3}));
}

static void testErase() {
  IntCache c(3); int v = 0;
  c.put(1, 10); c.put(2, 20); c.put(3, 30);
  assert(c.erase(2) && c.size() == 2 && !c.erase(2));     // repeat erase misses
  assert(!c.contains(2) && c.recencyOrder() == V<int>({3, 1}));
  c.put(4, 40);                                          // free slot: no eviction
  assert(c.size() == 3 && c.recencyOrder() == V<int>({4, 1, 3}));
  c.put(5, 50);                                          // drops LRU key 3
  assert(c.erase(4) && c.size() == 2 && c.recencyOrder() == V<int>({5, 1}));
  assert(c.get(1, v) && v == 10 && c.get(5, v) && v == 50);
}

static void testCapacityOneHotAndStringKeys() {
  IntCache one(1); int v = 0;
  one.put(1, 10); one.put(2, 20);                    // capacity 1 drops key 1
  assert(one.size() == 1 && !one.contains(1) && one.get(2, v) && v == 20);
  IntCache hot(2);                                   // alternately used keys
  for (int i = 0; i < 200; ++i) {
    hot.put(1, i); assert(hot.get(1, v) && v == i);
    hot.put(2, i); assert(hot.get(2, v) && v == i);
  }
  assert(hot.size() == 2 && hot.recencyOrder() == V<int>({2, 1}));
  LruCache<std::string, int> names(2);               // non-integral key type
  names.put("alpha", 1); names.put("beta", 2);
  assert(names.get("alpha", v) && v == 1);
  names.put("gamma", 3);                             // drops "beta"
  assert(names.size() == 2 && !names.contains("beta"));
  assert(names.recencyOrder() == V<std::string>({"gamma", "alpha"}));
}

static void testConcurrentAccess() {
  const int cap = 128, per = 1500;
  LruCache<int, int> c(cap);
  std::atomic<long long> hits{0}, misses{0};
  auto worker = [&](int t) {
    for (int i = 0; i < per; ++i) {
      int own = t * per + i, v = -1;                 // thread-private key range
      c.put(own, own * 2);
      if (c.get(own, v)) {                           // hit: value must be intact
        assert(v == own * 2);
        hits.fetch_add(1, std::memory_order_relaxed);
      } else {
        misses.fetch_add(1, std::memory_order_relaxed);
      }
      int shared = i % 64;                           // keys every thread touches
      c.put(shared, shared * 2);
      if (c.get(shared, v)) assert(v == shared * 2);
      if (i % 5 == 0) c.erase(shared);               // concurrent erase
      if (i % 11 == 0) assert(c.size() <= static_cast<std::size_t>(cap));
    }
  };
  std::thread th[4]{std::thread(worker, 0), std::thread(worker, 1),
                    std::thread(worker, 2), std::thread(worker, 3)};
  for (auto& t : th) t.join();
  assert(hits.load() + misses.load() == 4LL * per);  // one get(own) per loop
  assert(c.size() > 0 && c.size() <= static_cast<std::size_t>(cap));
  std::vector<int> want(cap);
  for (int i = 0; i < cap; ++i) { c.put(i, i * 2); want[i] = cap - 1 - i; }
  assert(c.size() == static_cast<std::size_t>(cap) && c.recencyOrder() == want);
  for (int i = 0, v = 0; i < cap; ++i) assert(c.get(i, v) && v == i * 2);
  assert(c.recencyOrder() == want);                  // the hits kept the order
}

int main() {
  testMissesAndBadCapacity();
  testEvictionOrder();
  testUpdateExistingKey();
  testErase();
  testCapacityOneHotAndStringKeys();
  testConcurrentAccess();
  std::puts("all LRU cache tests passed");
  return 0;
}
