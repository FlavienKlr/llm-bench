// Thread-safe LRU cache (C++17) with unit tests.
#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename Key, typename Value>
class LruCache {
 public:
  explicit LruCache(std::size_t capacity) : capacity_(capacity) {}

  std::optional<Value> get(const Key& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = map_.find(key);
    if (it == map_.end()) return std::nullopt;
    entries_.splice(entries_.begin(), entries_, it->second);  // mark MRU
    return it->second->second;
  }

  void put(const Key& key, const Value& value) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (capacity_ == 0) return;  // degenerate cache stores nothing
    auto it = map_.find(key);
    if (it != map_.end()) {                    // update existing key
      it->second->second = value;
      entries_.splice(entries_.begin(), entries_, it->second);
      return;
    }
    while (entries_.size() >= capacity_) {     // evict least recently used
      map_.erase(entries_.back().first);
      entries_.pop_back();
    }
    entries_.emplace_front(key, value);
    map_.emplace(key, entries_.begin());
  }

  bool erase(const Key& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = map_.find(key);
    if (it == map_.end()) return false;
    entries_.erase(it->second);
    map_.erase(it);
    return true;
  }

  std::size_t size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return map_.size();
  }

  std::vector<std::pair<Key, Value>> snapshot() const {  // MRU -> LRU
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<std::pair<Key, Value>> out;
    out.reserve(entries_.size());
    for (const Entry& e : entries_) out.push_back(e);
    return out;
  }

 private:
  using Entry = std::pair<Key, Value>;
  using ListIt = typename std::list<Entry>::iterator;
  std::size_t capacity_;
  std::list<Entry> entries_;
  std::unordered_map<Key, ListIt> map_;
  mutable std::mutex mutex_;
};

using IntCache = LruCache<int, int>;
using KeyVec = std::vector<int>;

static KeyVec keysOf(const IntCache& c) {
  KeyVec k;
  for (const auto& e : c.snapshot()) k.push_back(e.first);
  return k;
}

static void testEvictionOrder() {
  IntCache c(2);
  c.put(1, 10);
  c.put(2, 20);
  assert(c.get(1).value_or(-1) == 10);       // 1 becomes MRU
  c.put(3, 30);                              // evicts 2 (LRU)
  assert(!c.get(2).has_value());
  assert(c.get(1).value_or(-1) == 10);
  assert(c.get(3).value_or(-1) == 30);
  assert(keysOf(c) == KeyVec{3, 1});
}

static void testUpdateExistingKey() {
  IntCache c(3);
  c.put(1, 10);
  c.put(2, 20);
  c.put(1, 11);                              // in-place update, no growth
  assert(c.size() == 2);
  assert(c.get(1).value_or(-1) == 11);
  assert(keysOf(c) == KeyVec{1, 2});
  c.put(3, 30);
  c.put(4, 40);                              // evicts 2 (LRU), 1 survives
  assert(!c.get(2).has_value());
  assert(c.get(1).value_or(-1) == 11);
  assert(c.get(3).value_or(-1) == 30);
  assert(c.get(4).value_or(-1) == 40);
}

static void testErase() {
  IntCache c(3);
  c.put(1, 1);
  c.put(2, 2);
  c.put(3, 3);
  assert(c.erase(2));
  assert(!c.get(2).has_value());
  assert(!c.erase(2));                       // idempotent
  assert(c.size() == 2);
  assert(keysOf(c) == KeyVec{3, 1});
  c.put(4, 4);                               // evicts LRU key 1
  assert(!c.get(1).has_value());
  assert(c.get(3).value_or(-1) == 3);
  assert(c.get(4).value_or(-1) == 4);
}

static void testCapacityEviction() {
  IntCache c(3);
  for (int i = 1; i <= 4; ++i) c.put(i, i * 10);
  assert(c.size() == 3);
  assert(!c.get(1).has_value());
  for (int i = 2; i <= 4; ++i)
    assert(c.get(i).value_or(-1) == i * 10);
}

static void testConcurrentAccess() {
  const std::size_t kCapacity = 64;
  const int kThreads = 4;
  const int kOps = 5000;
  IntCache c(kCapacity);
  std::vector<std::thread> workers;
  workers.reserve(kThreads);
  for (int t = 0; t < kThreads; ++t) {
    workers.emplace_back([&c, t]() {
      for (int i = 0; i < kOps; ++i) {
        int key = (t * 31 + i) % 500;
        c.put(key, key + t);
        c.get(key);
        if (i % 7 == 0) c.erase(key);
        assert(c.size() <= kCapacity);
      }
    });
  }
  for (auto& w : workers) w.join();
  const auto snap = c.snapshot();
  std::set<int> seen;
  for (const auto& e : snap) {
    assert(seen.insert(e.first).second);     // no duplicate keys
    assert(c.get(e.first).value_or(-1) == e.second);
  }
  assert(snap.size() <= kCapacity);
  assert(c.size() == snap.size());
}

int main() {
  testEvictionOrder();
  testUpdateExistingKey();
  testErase();
  testCapacityEviction();
  testConcurrentAccess();
  return 0;
}
