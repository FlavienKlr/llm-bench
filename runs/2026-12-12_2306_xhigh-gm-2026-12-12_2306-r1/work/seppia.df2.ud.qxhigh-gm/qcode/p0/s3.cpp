// Thread-safe LRU cache template (C++17) with unit tests.
#include <atomic>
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
class LRUCache {
 public:
  using Size = std::size_t;
  explicit LRUCache(Size capacity) : cap_(capacity) {}
  LRUCache(const LRUCache&) = delete;
  LRUCache& operator=(const LRUCache&) = delete;

  // Lookup; promotes the entry to most-recently-used. False if absent.
  bool get(const K& key, V& out) {
    std::lock_guard<std::mutex> lk(mtx_);
    auto it = index_.find(key);
    if (it == index_.end()) return false;
    items_.splice(items_.begin(), items_, it->second);
    out = it->second->second;
    return true;
  }

  // Read-only lookup; does not change recency.
  std::optional<V> peek(const K& key) const {
    std::lock_guard<std::mutex> lk(mtx_);
    auto it = index_.find(key);
    if (it == index_.end()) return std::nullopt;
    return it->second->second;
  }

  // Insert or update; evicts the least-recently-used entry when full.
  void put(const K& key, const V& value) {
    if (cap_ == 0) return;
    std::lock_guard<std::mutex> lk(mtx_);
    if (auto it = index_.find(key); it != index_.end()) {
      it->second->second = value;
      items_.splice(items_.begin(), items_, it->second);
      return;
    }
    if (items_.size() >= cap_) {
      index_.erase(items_.back().first);
      items_.pop_back();
    }
    items_.push_front(std::make_pair(key, value));
    index_.emplace(key, items_.begin());
  }

  bool erase(const K& key) {
    std::lock_guard<std::mutex> lk(mtx_);
    auto it = index_.find(key);
    if (it == index_.end()) return false;
    items_.erase(it->second);
    index_.erase(it);
    return true;
  }

  Size size() const { std::lock_guard<std::mutex> lk(mtx_); return items_.size(); }
  Size capacity() const { return cap_; }
  bool empty() const { return size() == 0; }

  std::vector<K> keysMRUFirst() const {  // inspection helper used by tests
    std::lock_guard<std::mutex> lk(mtx_);
    std::vector<K> out;
    out.reserve(items_.size());
    for (const auto& kv : items_) out.push_back(kv.first);
    return out;
  }

 private:
  using ListIt = typename std::list<std::pair<K, V>>::iterator;
  mutable std::mutex mtx_;
  const Size cap_;
  std::list<std::pair<K, V>> items_;      // front = MRU, back = LRU
  std::unordered_map<K, ListIt> index_;
};

static void testEvictionOrderUpdatesAndErase() {
  LRUCache<int, std::string> c(3);
  assert(c.capacity() == 3 && c.empty());
  c.put(1, "one"); c.put(2, "two"); c.put(3, "three");
  std::string v;
  assert(c.size() == 3 && c.get(1, v) && v == "one");   // 1 -> MRU, 2 -> LRU
  assert((c.keysMRUFirst() == std::vector<int>{1, 3, 2}));
  c.put(4, "four");                                     // evicts 2
  assert(!c.peek(2) && c.size() == 3);
  assert((c.keysMRUFirst() == std::vector<int>{4, 1, 3}));

  c.put(3, "THREE");                                    // update in place
  assert(c.size() == 3 && c.peek(3).value() == "THREE");
  assert((c.keysMRUFirst() == std::vector<int>{3, 4, 1}));  // 3 refreshed
  c.put(5, "five");                                     // evicts LRU key 1
  assert(!c.peek(1) && c.peek(3).value() == "THREE");
  assert((c.keysMRUFirst() == std::vector<int>{5, 3, 4}));

  assert(c.erase(4) && !c.erase(4) && c.size() == 2);
  c.put(6, "six"); c.put(7, "seven"); c.put(8, "eight");  // evicts 3, then 5
  assert((c.keysMRUFirst() == std::vector<int>{8, 7, 6}));
  assert(!c.peek(5) && !c.peek(3) && !c.peek(4));
}

static void testCapacityEdges() {
  LRUCache<int, int> one(1);
  one.put(1, 10); one.put(2, 20);
  assert(one.size() == 1 && !one.peek(1) && one.peek(2).value() == 20);
  one.put(2, 21);  // update of an existing key must not evict
  assert(one.size() == 1 && one.peek(2).value() == 21 && !one.peek(1));

  LRUCache<int, int> zero(0);
  zero.put(1, 1);
  int got = -7;
  assert(zero.empty() && !zero.get(1, got) && got == -7);
}

static void testConcurrentContention() {
  constexpr int kThreads = 4, kOps = 4000, kKeys = 40;
  LRUCache<int, int> cache(16);  // tiny vs. working set: constant eviction
  std::atomic<int> bad{0};
  std::vector<std::thread> ts;
  for (int t = 0; t < kThreads; ++t) {
    ts.emplace_back([&cache, &bad, t] {
      for (int i = 0; i < kOps; ++i) {
        int key = (t * 7 + i) % kKeys;  // keys shared by all threads
        cache.put(key, i);
        int got = -1;
        cache.get(key, got);            // may miss: another thread evicted it
        if (got != -1 && (got < 0 || got >= kOps)) ++bad;
        if (i % 5 == 0) cache.erase((key + 1) % kKeys);
        if (cache.size() > cache.capacity()) ++bad;
      }
    });
  }
  for (auto& th : ts) th.join();
  assert(bad.load() == 0);
  assert(cache.size() > 0 && cache.size() <= cache.capacity());
  cache.put(9999, 42);  // now single-threaded: a fresh put must be readable
  int v = 0;
  assert(cache.get(9999, v) && v == 42 && cache.peek(9999).value() == 42);
}

static void testConcurrentNoLostEntries() {
  constexpr int kThreads = 4, kPer = 500;
  LRUCache<int, long long> cache(kThreads * kPer);  // room for every key
  std::vector<std::thread> ts;
  for (int t = 0; t < kThreads; ++t) {
    ts.emplace_back([&cache, t] {
      for (int i = 0; i < kPer; ++i) cache.put(t * 100000 + i, t * 1000000LL + i);
    });
  }
  for (auto& th : ts) th.join();
  assert(cache.size() == static_cast<std::size_t>(kThreads * kPer));
  for (int t = 0; t < kThreads; ++t)
    for (int i = 0; i < kPer; ++i)
      assert(cache.peek(t * 100000 + i).value_or(-1) == t * 1000000LL + i);
}

int main() {
  testEvictionOrderUpdatesAndErase();
  testCapacityEdges();
  testConcurrentContention();
  testConcurrentNoLostEntries();
}
