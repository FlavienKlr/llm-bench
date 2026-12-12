// Thread-safe LRU cache (C++17). Build: g++ -std=c++17 -pthread lru_cache.cpp
#include <cassert>
#include <cstddef>
#include <iostream>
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
    explicit LRUCache(std::size_t capacity = 16) : cap_(capacity) {}
    LRUCache(const LRUCache&) = delete;
    LRUCache& operator=(const LRUCache&) = delete;

    // Returns the value for key and marks it most-recently-used, or nullopt if absent.
    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        items_.splice(items_.begin(), items_, it->second);
        return it->second->second;
    }

    // Inserts or updates key (marking it most-recently-used), evicting LRU entries.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mu_);
        if (cap_ == 0) return;
        if (auto it = map_.find(key); it != map_.end()) {
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        while (map_.size() >= cap_) {   // drop least-recently-used entries
            map_.erase(items_.back().first);
            items_.pop_back();
        }
        items_.emplace_front(key, value);
        map_.emplace(key, items_.begin());
    }

    // Removes key if present; returns true when something was removed.
    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mu_);
        return map_.size();
    }

    // Recency order (most recent first); lets the tests verify eviction order.
    std::vector<K> orderMostRecentFirst() const {
        std::lock_guard<std::mutex> lock(mu_);
        std::vector<K> keys;
        keys.reserve(map_.size());
        for (const auto& kv : items_) keys.push_back(kv.first);
        return keys;
    }

private:
    std::size_t cap_;
    mutable std::mutex mu_;
    std::list<std::pair<K, V>> items_;  // front == most recently used
    using Iter = typename std::list<std::pair<K, V>>::iterator;
    std::unordered_map<K, Iter> map_;
};

static void testEvictionOrder() {
    LRUCache<int, int> c(3);
    c.put(1, 100); c.put(2, 200); c.put(3, 300);
    assert(c.orderMostRecentFirst() == std::vector<int>{3, 2, 1});
    assert(c.get(1) == 100);                       // a hit refreshes recency
    assert(c.orderMostRecentFirst() == std::vector<int>{1, 3, 2});
    c.put(4, 400);                                 // key 2 is now the LRU entry
    assert(!c.get(2).has_value());
    assert(c.size() == 3);
    assert(c.get(3) == 300 && c.get(4) == 400);
    assert(c.orderMostRecentFirst() == std::vector<int>{4, 3, 1});
    c.put(5, 500);                                 // now key 1 is evicted
    assert(!c.get(1).has_value());
    assert(c.orderMostRecentFirst() == std::vector<int>{5, 4, 3});
}

static void testUpdateExistingKey() {
    LRUCache<std::string, int> c(2);
    c.put("a", 1); c.put("b", 2); c.put("a", 11);  // update evicts nothing
    assert(c.size() == 2);
    assert(c.get("a") == 11 && c.get("b") == 2);
    assert(c.orderMostRecentFirst() == std::vector<std::string>{"b", "a"});
    c.put("c", 3);                                 // "b" is the LRU entry
    assert(!c.get("b").has_value());
    assert(c.get("a") == 11 && c.get("c") == 3);
    assert(c.size() == 2);
}

static void testErase() {
    LRUCache<int, int> c(3);
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    assert(c.erase(2));
    assert(!c.get(2).has_value());
    assert(!c.erase(2));
    assert(c.size() == 2);
    c.put(4, 4);                                   // still room: no eviction
    assert(c.size() == 3);
    assert(c.orderMostRecentFirst() == std::vector<int>{4, 3, 1});
    c.put(5, 5);                                   // now key 1 is evicted
    assert(!c.get(1).has_value());
    assert(c.orderMostRecentFirst() == std::vector<int>{5, 4, 3});
}

static void testTinyCapacity() {
    LRUCache<int, int> c(1);
    c.put(1, 1); c.put(2, 2);
    assert(c.size() == 1);
    assert(c.get(2) == 2 && !c.get(1).has_value());
    c.put(2, 22);
    assert(c.size() == 1 && c.get(2) == 22);
}

static void testConcurrentDisjointKeys() {
    constexpr int kThreads = 4, kPerThread = 250;
    LRUCache<int, int> cache(kThreads * kPerThread);
    std::vector<std::thread> pool;
    for (int t = 0; t < kThreads; ++t) {
        pool.emplace_back([&cache, t] {
            for (int i = 0; i < kPerThread; ++i) {
                cache.put(t * kPerThread + i, t * 1000 + i);
                assert(cache.get(t * kPerThread + i) == t * 1000 + i);
            }
        });
    }
    for (auto& th : pool) th.join();
    assert(cache.size() == kThreads * kPerThread);
    for (int t = 0; t < kThreads; ++t)
        for (int i = 0; i < kPerThread; ++i)
            assert(cache.get(t * kPerThread + i) == t * 1000 + i);
}

static void testConcurrentMixedOperations() {
    LRUCache<int, int> cache(16);                  // contended puts/gets/erases
    std::vector<std::thread> pool;
    for (int t = 0; t < 4; ++t) {
        pool.emplace_back([&cache, t] {
            unsigned s = 0x9e3779b9u + 7919u * t;
            for (int i = 0; i < 20000; ++i) {
                s ^= s << 13; s ^= s >> 17; s ^= s << 5;   // xorshift32
                int key = static_cast<int>(s % 100u);
                if (i % 3 == 0) cache.put(key, i);
                else if (i % 3 == 1) (void)cache.get(key);
                else cache.erase(key);
            }
        });
    }
    for (auto& th : pool) th.join();
    assert(cache.size() <= 16);
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testTinyCapacity();
    testConcurrentDisjointKeys();
    testConcurrentMixedOperations();
    std::cout << "All LRU cache tests passed.\n";
    return 0;
}
