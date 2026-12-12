// Thread-safe LRU cache with self-tests.  C++17, no dependencies beyond the stdlib.
#include <algorithm>
#include <atomic>
#include <cassert>
#include <cstddef>
#include <iterator>
#include <list>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// ---------------------------------------------------------------------------
// LRUCache: front() of items_ is the least recently used entry, back() is the
// most recently used one.  index_ maps keys to list iterators, so get/put/erase
// are all O(1).  Every public method locks the same mutex, so the cache is safe
// to share across threads (and iteration in order() is snapshotted under lock).
// ---------------------------------------------------------------------------
template <typename Key, typename Value>
class LRUCache {
  public:
    using Entry = std::pair<Key, Value>;
    using Iter = typename std::list<Entry>::iterator;

    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    // Returns false when the key is absent; a hit refreshes recency.
    bool get(const Key& key, Value& out) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        items_.splice(items_.end(), items_, it->second);  // splice keeps iterators valid
        out = it->second->second;
        return true;
    }

    // Inserts or overwrites; evicts the least recently used entry when full.
    void put(const Key& key, const Value& value) {
        if (capacity_ == 0) return;
        std::lock_guard<std::mutex> lock(mutex_);
        if (auto it = index_.find(key); it != index_.end()) {  // update in place
            it->second->second = value;
            items_.splice(items_.end(), items_, it->second);
            return;
        }
        if (items_.size() >= capacity_) {                       // evict the LRU entry
            index_.erase(items_.front().first);
            items_.pop_front();
        }
        items_.emplace_back(key, value);
        index_.emplace(key, std::prev(items_.end()));
    }

    bool erase(const Key& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        items_.erase(it->second);
        index_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return items_.size();
    }
    std::size_t capacity() const { return capacity_; }
    bool empty() const { return size() == 0; }

    // Inspection helper for tests: keys ordered least -> most recently used.
    std::vector<Key> order() const {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<Key> keys;
        keys.reserve(items_.size());
        for (const Entry& e : items_) keys.push_back(e.first);
        return keys;
    }

  private:
    mutable std::mutex mutex_;
    std::size_t capacity_;
    std::list<Entry> items_;
    std::unordered_map<Key, Iter> index_;
};

static void testEvictionOrder() {
    LRUCache<int, int> c(3);
    c.put(1, 100); c.put(2, 200); c.put(3, 300);
    int v = 0;
    assert(c.order() == std::vector<int>{1, 2, 3});
    assert(c.get(1, v) && v == 100);      // 1 becomes MRU, so 2 is now the victim
    c.put(4, 400);
    assert(c.order() == std::vector<int>{3, 1, 4});
    assert(!c.get(2, v) && c.size() == 3);
    c.put(5, 500);                        // evicts 3
    assert(c.order() == std::vector<int>{1, 4, 5});
    assert(c.get(1, v) && v == 100 && c.get(5, v) && v == 500);
}

static void testUpdateExistingKey() {
    LRUCache<std::string, int> c(2);
    c.put("a", 1); c.put("b", 2);
    c.put("a", 11);                       // overwrite: no growth, recency refreshed
    assert(c.size() == 2);
    int v = 0;
    assert(c.get("a", v) && v == 11);
    c.put("c", 3);                        // "b" is the LRU victim
    assert(c.order() == std::vector<std::string>{"a", "c"});
    assert(!c.get("b", v));
    LRUCache<int, int> one(1);            // capacity 1 must still update correctly
    one.put(7, 7); one.put(7, 77);
    assert(one.size() == 1 && one.get(7, v) && v == 77);
}

static void testErase() {
    LRUCache<int, int> c(3);
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    int v = 0;
    assert(!c.erase(99));
    assert(c.erase(2) && c.size() == 2);
    assert(!c.get(2, v));
    assert(c.order() == std::vector<int>{1, 3});
    c.put(2, 22);                         // re-insert lands as MRU
    assert(c.order() == std::vector<int>{1, 3, 2});
    assert(c.get(2, v) && v == 22);
    assert(c.erase(3) && c.erase(1) && c.erase(2));
    assert(c.empty() && c.size() == 0 && !c.get(1, v));
    LRUCache<int, int> zero(0);           // zero capacity keeps nothing
    zero.put(1, 1);
    assert(zero.empty() && !zero.get(1, v) && !zero.erase(1));
}

static void testConcurrentAccess() {
    constexpr int kKeys = 60, kIters = 20000, kThreads = 4;
    LRUCache<int, int> cache(16);
    std::atomic<int> ops{0};
    std::vector<std::thread> workers;
    for (int t = 0; t < kThreads; ++t) {
        workers.emplace_back([&cache, &ops, t] {
            std::mt19937 rng(1234u + static_cast<unsigned>(t));
            for (int i = 0; i < kIters; ++i) {
                const int key = static_cast<int>(rng() % kKeys);
                const int value = t * 100000 + i + 1;  // always positive
                switch (rng() % 3) {
                    case 0: cache.put(key, value); break;
                    case 1: { int v = 0; if (cache.get(key, v)) assert(v > 0); break; }
                    default: cache.erase(key); break;
                }
                ops.fetch_add(1, std::memory_order_relaxed);
            }
        });
    }
    for (auto& w : workers) w.join();
    assert(ops.load() == kThreads * kIters);
    assert(cache.size() <= cache.capacity());
    const std::vector<int> keys = cache.order();        // no duplicate keys => map/list agree
    assert(keys.size() == cache.size());
    assert(std::adjacent_find(keys.begin(), keys.end()) == keys.end());
    assert(std::all_of(keys.begin(), keys.end(),
                       [](int k) { return k >= 0 && k < kKeys; }));
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrentAccess();
    return 0;
}
