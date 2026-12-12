#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Thread-safe LRU cache. Evicts the least-recently-used entry when the
// capacity is exceeded. Every public method is serialized by one mutex.
template <typename K, typename V>
class LRUCache {
public:
    using ListIt = typename std::list<std::pair<K, V>>::iterator;

    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {
        assert(capacity > 0);
    }

    // Returns true on hit; writes value to out and marks key most-recently-used.
    bool get(const K& key, V& out) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        items_.splice(items_.end(), items_, it->second);  // move node to MRU end
        out = it->second->second;
        return true;
    }

    // Inserts or updates a key; evicts the LRU entry when at capacity.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = index_.find(key);
        if (it != index_.end()) {
            it->second->second = value;
            items_.splice(items_.end(), items_, it->second);
            return;
        }
        if (items_.size() >= capacity_) {
            index_.erase(items_.front().first);
            items_.pop_front();
        }
        index_[key] = items_.insert(items_.end(), std::make_pair(key, value));
    }

    // Removes a key; returns true if it was present.
    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        items_.erase(it->second);
        index_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mu_);
        return items_.size();
    }

    // Keys ordered from least-recently-used to most-recently-used (test helper).
    std::vector<K> lruOrder() const {
        std::lock_guard<std::mutex> lock(mu_);
        std::vector<K> out;
        out.reserve(items_.size());
        for (const auto& kv : items_) out.push_back(kv.first);
        return out;
    }

private:
    std::size_t capacity_;
    std::list<std::pair<K, V>> items_;  // front = least recently used
    std::unordered_map<K, ListIt> index_;
    mutable std::mutex mu_;
};

static void testEvictionOrder() {
    LRUCache<int, int> cache(2);
    int v = 0;
    cache.put(1, 10);
    cache.put(2, 20);
    assert(cache.get(1, v) && v == 10);  // get makes 1 the MRU entry
    cache.put(3, 30);                    // over capacity: evicts LRU key 2
    assert(!cache.get(2, v));
    assert(cache.get(1, v) && v == 10);
    assert(cache.get(3, v) && v == 30);
    const std::vector<int> order = cache.lruOrder();
    assert(order.size() == 2 && order[0] == 1 && order[1] == 3);
}

static void testUpdateExistingKey() {
    LRUCache<std::string, int> cache(2);
    int v = 0;
    cache.put("a", 1);
    cache.put("b", 2);
    cache.put("a", 42);  // in-place update: no eviction, "a" becomes MRU
    assert(cache.size() == 2);
    assert(cache.get("a", v) && v == 42);
    cache.put("c", 3);   // now evicts LRU key "b"
    assert(cache.size() == 2);
    assert(!cache.get("b", v));
    assert(cache.get("a", v) && v == 42);
    assert(cache.get("c", v) && v == 3);
}

static void testErase() {
    LRUCache<int, int> cache(3);
    int v = 0;
    cache.put(1, 1);
    cache.put(2, 2);
    cache.put(3, 3);
    assert(cache.erase(2));
    assert(!cache.get(2, v));
    assert(!cache.erase(2));  // erasing a missing key returns false
    assert(cache.size() == 2);
    cache.put(2, 22);         // reinsertion after erase works
    assert(cache.get(2, v) && v == 22);
    cache.erase(1);
    cache.erase(3);
    assert(cache.size() == 1);
    assert(cache.get(2, v) && v == 22);
}

static void testConcurrentAccess() {
    // Each thread uses a disjoint key range, so its own erase cannot
    // interfere with its put/get pair, while all four threads hammer the
    // shared structure and mutex with constant evictions.
    LRUCache<int, long> cache(32);
    constexpr int kKeys = 200, kIters = 2000, kThreads = 4;
    std::vector<std::thread> threads;
    threads.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t) {
        threads.emplace_back([&cache, t] {
            const int base = t * kKeys;
            for (int i = 0; i < kIters; ++i) {
                const int key = base + (i * 7) % kKeys;
                cache.put(key, i);
                long v = 0;
                assert(cache.get(key, v) && v == i);  // just set: must hit
                if (i % 4 == 0) cache.erase(base + (i * 7 + 3) % kKeys);
            }
        });
    }
    for (auto& th : threads) th.join();
    assert(cache.size() <= 32);                          // capacity respected
    for (int i = 0; i < 40; ++i) cache.put(10000 + i, i);  // fill deterministically
    assert(cache.size() == 32);
    long v = 0;
    assert(!cache.get(10000, v));            // oldest fresh key was evicted
    assert(cache.get(10039, v) && v == 39);  // newest keys survive
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrentAccess();
    return 0;
}
