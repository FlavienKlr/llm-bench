#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <optional>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>
#include <iostream>

// Thread-safe LRU cache. Front of list = most recently used.
template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {
        assert(capacity > 0);
    }

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        lru_.splice(lru_.begin(), lru_, it->second); // mark as most recently used
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mtx_);
        if (auto it = map_.find(key); it != map_.end()) {
            it->second->second = value;              // update existing key
            lru_.splice(lru_.begin(), lru_, it->second);
            return;
        }
        lru_.emplace_front(key, value);
        map_[key] = lru_.begin();
        if (map_.size() > capacity_) {               // evict least recently used
            map_.erase(lru_.back().first);
            lru_.pop_back();
        }
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        lru_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mtx_);
        return map_.size();
    }

private:
    std::size_t capacity_;
    mutable std::mutex mtx_;
    std::list<std::pair<K, V>> lru_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

static void testEvictionOrder() {
    LRUCache<int, int> c(2);
    c.put(1, 10);
    c.put(2, 20);
    assert(c.get(1) == 10);      // get(1) makes 1 most recent, 2 becomes LRU
    c.put(3, 30);                // evicts 2
    assert(!c.get(2).has_value());
    assert(c.get(1) == 10);
    assert(c.get(3) == 30);
    assert(c.size() == 2);

    LRUCache<int, int> d(2);     // update promotes key before eviction
    d.put(1, 1); d.put(2, 2);
    d.put(1, 100);               // 1 is now most recent, 2 is LRU
    d.put(3, 3);                 // evicts 2, not 1
    assert(!d.get(2).has_value());
    assert(d.get(1) == 100);
    assert(d.get(3) == 3);
}

static void testUpdateExistingKey() {
    LRUCache<int, int> c(3);
    c.put(1, 1);
    c.put(2, 2);
    c.put(1, 42);
    assert(c.size() == 2);
    assert(c.get(1) == 42);
    assert(c.get(2) == 2);
    c.put(1, 7);
    assert(c.size() == 2 && c.get(1) == 7);
}

static void testErase() {
    LRUCache<int, int> c(3);
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    assert(c.erase(2));
    assert(!c.erase(2));         // erasing missing key returns false
    assert(!c.get(2).has_value());
    assert(c.size() == 2);
    assert(c.get(1) == 1 && c.get(3) == 3);
    c.put(4, 4);                 // after erase, eviction targets 1 (LRU)
    assert(!c.get(1).has_value());
    assert(c.size() == 3);
}

static void testConcurrentAccess() {
    constexpr std::size_t capacity = 50;
    constexpr int numThreads = 4, iters = 2000;
    LRUCache<int, int> c(capacity);
    std::vector<std::thread> threads;
    std::vector<bool> ok(numThreads, true);
    for (int t = 0; t < numThreads; ++t) {
        threads.emplace_back([&c, &ok, t, iters]() {
            for (int i = 0; i < iters; ++i) {
                int key = t * 10000 + i;
                c.put(key, key);
                if (auto v = c.get(key); v.has_value() && *v != key) ok[t] = false;
                if (i % 7 == 0) c.erase(key);
                (void)c.get(-1); // guaranteed miss
            }
        });
    }
    for (auto& th : threads) th.join();
    for (bool t : ok) assert(t);
    assert(c.size() <= capacity);
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrentAccess();
    std::cout << "All LRU cache tests passed.\n";
    return 0;
}
