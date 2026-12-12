// lru_cache.cpp -- thread-safe LRU cache with capacity eviction + unit tests.
// Build: g++ -std=c++17 -pthread -O2 lru_cache.cpp && ./a.out
#include <cassert>
#include <atomic>
#include <cstddef>
#include <iostream>
#include <list>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Least-recently-used cache. Every public member is safe to call concurrently.
template <typename Key, typename Value>
class LruCache {
  public:
    explicit LruCache(std::size_t capacity) : capacity_(capacity) {
        assert(capacity_ > 0 && "LRU capacity must be positive");
    }
    LruCache(const LruCache&) = delete;
    LruCache& operator=(const LruCache&) = delete;

    // Returns false when the key is absent; a hit promotes the key to most-recently-used.
    bool get(const Key& key, Value& out) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        items_.splice(items_.begin(), items_, it->second);  // move node to front
        out = it->second->second;
        return true;
    }

    // Inserts or updates a key, then evicts least-recently-used entries until size <= capacity.
    void put(const Key& key, const Value& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it != index_.end()) {                 // update in place, refresh MRU position
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        items_.emplace_front(key, value);
        index_.emplace(key, items_.begin());
        while (items_.size() > capacity_) {       // evict from the back (LRU end)
            index_.erase(items_.back().first);
            items_.pop_back();
        }
    }

    bool erase(const Key& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        items_.erase(it->second);
        index_.erase(it);
        return true;
    }

    bool contains(const Key& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        return index_.find(key) != index_.end();
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return items_.size();
    }

    std::size_t capacity() const { return capacity_; }

    // Snapshot of keys, most-recently-used first (eviction removes from the end).
    std::vector<Key> keysInLruOrder() const {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<Key> keys;
        keys.reserve(items_.size());
        for (const auto& entry : items_) keys.push_back(entry.first);
        return keys;
    }

  private:
    using Item = std::pair<Key, Value>;
    using ItemIt = typename std::list<Item>::iterator;
    std::size_t capacity_;
    mutable std::mutex mutex_;
    std::list<Item> items_;                  // front = most recently used
    std::unordered_map<Key, ItemIt> index_;  // list iterators stay valid across edits
};

static void testPutGetAndCapacity() {
    LruCache<int, int> cache(2);
    int value = 0;
    assert(cache.capacity() == 2 && cache.size() == 0);
    assert(!cache.get(7, value));
    cache.put(1, 10);
    cache.put(2, 20);
    assert(cache.size() == 2);
    assert(cache.get(1, value) && value == 10);
    assert(cache.get(2, value) && value == 20);
    cache.put(3, 30);                    // over capacity -> evicts LRU key 1
    assert(cache.size() == 2 && !cache.contains(1));
    assert(cache.contains(2) && cache.contains(3));
}

static void testUpdateExistingKey() {
    LruCache<std::string, int> cache(2);
    cache.put("a", 1);
    cache.put("b", 2);
    cache.put("a", 42);                  // update: no growth, becomes MRU
    int value = 0;
    assert(cache.size() == 2 && cache.get("a", value) && value == 42);
    assert(cache.keysInLruOrder() == std::vector<std::string>({"a", "b"}));
    cache.put("c", 3);                   // "a" refreshed -> "b" is now the LRU victim
    assert(!cache.contains("b") && cache.contains("a") && cache.contains("c"));
}

static void testEvictionOrder() {
    LruCache<int, int> cache(3);
    for (int i = 1; i <= 3; ++i) cache.put(i, i * 10);
    int value = 0;
    assert(cache.get(1, value) && value == 10);           // 1 becomes MRU
    assert(cache.keysInLruOrder() == std::vector<int>({1, 3, 2}));
    cache.put(4, 40);                                     // evicts key 2
    assert(cache.keysInLruOrder() == std::vector<int>({4, 1, 3}));
    cache.put(5, 50);                                     // evicts key 3
    assert(cache.keysInLruOrder() == std::vector<int>({5, 4, 1}));
    assert(cache.size() == 3);
    for (int i = 6; i <= 20; ++i) cache.put(i, i);        // size never exceeds capacity
    assert(cache.size() == 3 && cache.contains(20) && cache.contains(19));
    assert(cache.keysInLruOrder() == std::vector<int>({20, 19, 18}));
}

static void testErase() {
    LruCache<int, int> cache(3);
    cache.put(1, 1);
    cache.put(2, 2);
    cache.put(3, 3);
    assert(cache.erase(2) && !cache.contains(2) && cache.size() == 2);
    assert(!cache.erase(2) && !cache.erase(99) && cache.size() == 2);
    assert(cache.keysInLruOrder() == std::vector<int>({3, 1}));
    cache.put(4, 4);                                      // fits: nothing evicted yet
    assert(cache.keysInLruOrder() == std::vector<int>({4, 3, 1}));
    cache.put(5, 5);                                      // evicts LRU key 1
    assert(cache.keysInLruOrder() == std::vector<int>({5, 4, 3}));
    int value = 0;
    assert(!cache.get(2, value));
    cache.put(2, 22);                                     // re-adding an erased key works
    assert(cache.get(2, value) && value == 22 && cache.size() == 3);
    cache.put(6, 6);
    assert(cache.keysInLruOrder() == std::vector<int>({6, 2, 5}));
}

static void testSingleSlot() {
    LruCache<int, int> cache(1);
    int value = 0;
    cache.put(1, 1);
    assert(cache.size() == 1);
    cache.put(2, 2);                                      // immediately evicts key 1
    assert(!cache.contains(1) && cache.contains(2) && cache.size() == 1);
    assert(cache.erase(2) && cache.size() == 0 && cache.keysInLruOrder().empty());
    assert(!cache.get(2, value));
}

static void testConcurrentAccess() {
    constexpr int kThreads = 4, kIters = 20000;
    constexpr std::size_t kCap = 64;
    LruCache<int, int> cache(kCap);
    std::atomic<long> hits{0}, erases{0};
    std::vector<std::thread> workers;
    for (int t = 0; t < kThreads; ++t) {
        workers.emplace_back([&cache, &hits, &erases, t] {
            for (int i = 0; i < kIters; ++i) {
                const int key = (t * 977 + i * 31) % 256;   // overlapping key space
                cache.put(key, key * key);
                int value = 0;
                if (cache.get(key, value)) ++hits;          // may race with eviction
                if (i % 7 == 0 && cache.erase(key)) ++erases;
                if (i % 1000 == 0)
                    assert(cache.keysInLruOrder().size() <= kCap);  // snapshot stays legal
            }
        });
    }
    for (auto& worker : workers) worker.join();
    assert(cache.size() <= kCap && cache.size() == cache.keysInLruOrder().size());
    assert(hits > 0 && erases > 0);                          // real work happened
    int value = 0;
    cache.put(1 << 20, 7);
    assert(cache.get(1 << 20, value) && value == 7);
}

int main() {
    testPutGetAndCapacity();
    testUpdateExistingKey();
    testEvictionOrder();
    testErase();
    testSingleSlot();
    testConcurrentAccess();
    std::cout << "All LRU cache tests passed.\n";
    return 0;
}
