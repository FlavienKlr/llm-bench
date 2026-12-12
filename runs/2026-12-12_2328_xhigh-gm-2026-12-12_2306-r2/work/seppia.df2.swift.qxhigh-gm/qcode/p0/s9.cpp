#include <atomic>
#include <cassert>
#include <cstddef>
#include <iostream>
#include <list>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Thread-safe fixed-capacity LRU cache.
template <typename K, typename V>
class LRUCache {
public:
  explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}
  LRUCache(const LRUCache&) = delete;
  LRUCache& operator=(const LRUCache&) = delete;

  bool get(const K& key, V& out) {  // promotes key to most-recently-used
    std::lock_guard<std::mutex> lk(mtx_);
    auto it = map_.find(key);
    if (it == map_.end()) return false;
    items_.splice(items_.begin(), items_, it->second);
    out = it->second->second;
    return true;
  }

  bool contains(const K& key) const {
    std::lock_guard<std::mutex> lk(mtx_);
    return map_.find(key) != map_.end();
  }

  void put(const K& key, const V& value) {  // insert/update, evict LRU if full
    std::lock_guard<std::mutex> lk(mtx_);
    if (capacity_ == 0) return;
    auto it = map_.find(key);
    if (it != map_.end()) {
      it->second->second = value;
      items_.splice(items_.begin(), items_, it->second);
      return;
    }
    if (map_.size() == capacity_) {
      map_.erase(items_.back().first);
      items_.pop_back();
    }
    items_.emplace_front(key, value);
    map_.emplace(key, items_.begin());
  }

  bool erase(const K& key) {
    std::lock_guard<std::mutex> lk(mtx_);
    auto it = map_.find(key);
    if (it == map_.end()) return false;
    items_.erase(it->second);
    map_.erase(it);
    return true;
  }

  std::size_t size() const {
    std::lock_guard<std::mutex> lk(mtx_);
    return map_.size();
  }
  std::size_t capacity() const { return capacity_; }
  bool empty() const { return size() == 0; }

  std::vector<K> keysLRUToMRU() const {  // helper: recency order (LRU first)
    std::lock_guard<std::mutex> lk(mtx_);
    std::vector<K> keys;
    keys.reserve(items_.size());
    for (auto it = items_.rbegin(); it != items_.rend(); ++it) keys.push_back(it->first);
    return keys;
  }

private:
  using List = std::list<std::pair<K, V>>;  // front = MRU, back = LRU
  std::size_t capacity_;
  mutable std::mutex mtx_;
  List items_;
  std::unordered_map<K, typename List::iterator> map_;
};

namespace {

void testEvictionOrder() {
  LRUCache<int, std::string> c(3);
  c.put(1, "a"); c.put(2, "b"); c.put(3, "c");
  assert((c.keysLRUToMRU() == std::vector<int>{1, 2, 3}));
  std::string v;
  assert(c.get(1, v) && v == "a");                 // 1 becomes MRU
  assert((c.keysLRUToMRU() == std::vector<int>{2, 3, 1}));
  c.put(4, "d");                                   // evicts LRU key 2
  assert(!c.contains(2) && c.size() == 3);
  assert((c.keysLRUToMRU() == std::vector<int>{3, 1, 4}));
  assert(c.get(3, v) && v == "c");
  c.put(1, "a2");                                  // update refreshes recency
  c.put(5, "e");                                   // evicts 4
  assert(!c.contains(4) && c.contains(1) && c.contains(3) && c.contains(5));
  assert((c.keysLRUToMRU() == std::vector<int>{3, 1, 5}));
}

void testUpdateExistingKey() {
  LRUCache<int, int> c(2);
  c.put(1, 10); c.put(2, 20);
  c.put(1, 11);                                    // update, no eviction
  int v = 0;
  assert(c.get(1, v) && v == 11);
  assert(c.size() == 2);
  assert((c.keysLRUToMRU() == std::vector<int>{2, 1}));
  c.put(3, 30);                                    // evicts LRU key 2
  assert(!c.contains(2) && c.contains(1) && c.contains(3));
}

void testErase() {
  LRUCache<int, int> c(3);
  c.put(1, 1); c.put(2, 2); c.put(3, 3);
  assert(!c.erase(99) && c.size() == 3);
  assert(c.erase(2) && !c.contains(2) && c.size() == 2);
  int v = -1;
  assert(!c.get(2, v) && !c.erase(2));
  c.put(4, 4); c.put(5, 5);                        // evicts key 1, keeps 3
  assert(c.size() == 3 && c.contains(4) && c.contains(5) && !c.contains(1));
  c.put(2, 22);                                    // re-insert after erase
  assert(c.get(2, v) && v == 22 && !c.contains(3));
  c.put(6, 6); c.put(7, 7);
  assert(!c.contains(5) && c.contains(2));
}

void testZeroCapacity() {
  LRUCache<int, int> c(0);
  c.put(1, 1);
  assert(c.empty());
  int v = 0;
  assert(!c.get(1, v) && !c.erase(1) && c.size() == 0);
}

void testConcurrentAccess() {
  constexpr int kThreads = 4, kOps = 5000;
  LRUCache<int, int> c(64);
  std::atomic<long> ops{0};
  std::vector<std::thread> workers;
  workers.reserve(kThreads);
  for (int t = 0; t < kThreads; ++t) {
    workers.emplace_back([&c, &ops, t] {
      for (int i = 0; i < kOps; ++i) {
        int key = (t * kOps + i) % 200;
        c.put(key, key);
        int v = -1;
        (void)c.get(key, v);
        if (i % 3 == 0) c.erase(key);
        ops.fetch_add(1, std::memory_order_relaxed);
      }
    });
  }
  for (auto& w : workers) w.join();
  assert(ops.load() == static_cast<long>(kThreads) * kOps);
  assert(c.size() > 0 && c.size() <= c.capacity());
  int v = 0;
  for (int key = 0; key < 200; ++key) assert(!c.get(key, v) || v == key);
}

}  // namespace

int main() {
  testEvictionOrder();
  testUpdateExistingKey();
  testErase();
  testZeroCapacity();
  testConcurrentAccess();
  std::cout << "all LRU cache tests passed\n";
  return 0;
}
