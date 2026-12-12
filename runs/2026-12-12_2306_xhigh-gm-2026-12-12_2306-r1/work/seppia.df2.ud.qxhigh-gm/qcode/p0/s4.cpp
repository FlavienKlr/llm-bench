#include <cassert>
#include <cstddef>
#include <cstdio>
#include <list>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Thread-safe Least Recently Used cache.
template <typename Key, typename Value>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {
        assert(capacity_ > 0);
    }

    LRUCache(const LRUCache&) = delete;
    LRUCache& operator=(const LRUCache&) = delete;

    // Copies the value for `key` into `out` and marks the key as most recently
    // used. Returns false if the key is not present.
    bool get(const Key& key, Value& out) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        entries_.splice(entries_.begin(), entries_, it->second);
        out = it->second->second;
        return true;
    }

    // Inserts or updates `key`, marks it most recently used, and evicts the
    // least recently used entry if the cache exceeds its capacity.
    void put(const Key& key, const Value& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (auto it = index_.find(key); it != index_.end()) {
            it->second->second = value;
            entries_.splice(entries_.begin(), entries_, it->second);
            return;
        }
        entries_.emplace_front(key, value);
        index_.emplace(key, entries_.begin());
        if (entries_.size() > capacity_) {
            index_.erase(entries_.back().first);
            entries_.pop_back();
        }
    }

    // Removes `key` if present; returns the number of elements erased (0 or 1).
    std::size_t erase(const Key& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (auto it = index_.find(key); it == index_.end()) return 0;
        entries_.erase(it->second);
        index_.erase(it);
        return 1;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return index_.size();
    }

private:
    using List = std::list<std::pair<Key, Value>>;  // front == most recently used
    std::size_t capacity_;
    mutable std::mutex mutex_;
    List entries_;
    std::unordered_map<Key, typename List::iterator> index_;
};

static void testEvictionOrder() {
    LRUCache<int, int> cache(3);
    int v = 0;
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.size() == 3);
    assert(cache.get(1, v) && v == 10);  // 1 becomes MRU; 2 is now LRU
    cache.put(4, 40);                    // must evict key 2
    assert(!cache.get(2, v));
    assert(cache.get(1, v) && v == 10);
    assert(cache.get(3, v) && v == 30);
    assert(cache.get(4, v) && v == 40);
    assert(cache.size() == 3);

    LRUCache<int, int> tiny(1);  // capacity 1 always evicts the previous key
    tiny.put(7, 70);
    tiny.put(8, 80);
    assert(tiny.size() == 1);
    assert(!tiny.get(7, v));
    assert(tiny.get(8, v) && v == 80);
}

static void testUpdateExistingKey() {
    LRUCache<std::string, int> cache(2);
    int v = 0;
    cache.put("a", 1);
    cache.put("b", 2);
    cache.put("a", 11);  // updates in place, "a" becomes MRU, size unchanged
    assert(cache.size() == 2);
    assert(cache.get("a", v) && v == 11);
    cache.put("c", 3);  // now evicts "b" (the LRU)
    assert(!cache.get("b", v));
    assert(cache.size() == 2);
    assert(cache.get("a", v) && v == 11);
    assert(cache.get("c", v) && v == 3);
}

static void testErase() {
    LRUCache<int, int> cache(3);
    int v = 0;
    cache.put(1, 1);
    cache.put(2, 2);
    cache.put(3, 3);
    assert(cache.erase(2) == 1);
    assert(cache.erase(2) == 0);  // second erase removes nothing
    assert(cache.size() == 2);
    assert(!cache.get(2, v));
    cache.put(4, 4);  // order: 4,3,1 -- no eviction yet
    assert(cache.size() == 3);
    assert(cache.get(1, v) && v == 1);  // order: 1,4,3 -- key 3 is LRU
    cache.put(5, 5);  // evicts key 3
    assert(!cache.get(3, v));
    assert(cache.get(4, v) && v == 4);
    assert(cache.get(5, v) && v == 5);
}

static void testConcurrentAccess() {
    constexpr int kThreads = 4;
    constexpr int kIterations = 2000;
    LRUCache<int, int> cache(50);
    std::vector<std::thread> workers;
    workers.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t) {
        workers.emplace_back([&cache, t] {
            for (int i = 0; i < kIterations; ++i) {
                const int key = t * 100000 + i;  // unique per thread
                cache.put(key, i);
                int v = -1;
                // Key may have been evicted meanwhile; if found, value must be exact.
                if (cache.get(key, v)) assert(v == i);
                cache.get(i, v);      // shared keys across threads
                cache.erase(i % 7);   // concurrent erasures
            }
        });
    }
    for (std::thread& w : workers) w.join();
    assert(cache.size() <= 50);
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrentAccess();
    std::puts("All LRU cache tests passed.");
    return 0;
}
