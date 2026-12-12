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

// Thread-safe Least Recently Used cache.
template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    // Returns a copy of the value for key, marking it most-recently-used.
    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        list_.splice(list_.begin(), list_, it->second); // move to MRU
        return it->second->second;
    }

    // Inserts or updates key; evicts LRU entry when over capacity.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (capacity_ == 0) return;
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        if (map_.size() >= capacity_) evict();
        list_.emplace_front(key, value);
        map_[key] = list_.begin();
    }

    // Removes key; returns true if it was present.
    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.size();
    }

private:
    void evict() {
        auto lru = std::prev(list_.end());
        map_.erase(lru->first);
        list_.pop_back();
    }

    std::size_t capacity_;
    mutable std::mutex mutex_;
    std::list<std::pair<K, V>> list_; // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

void test_eviction_order() {
    LRUCache<std::string, int> cache(2);
    cache.put("a", 1);
    cache.put("b", 2);
    assert(cache.get("a") == 1);        // 'a' becomes MRU
    cache.put("c", 3);                  // evicts 'b' (LRU)
    assert(cache.get("a") == 1);
    assert(!cache.get("b").has_value());
    assert(cache.get("c") == 3);
    assert(cache.size() == 2);
}

void test_update_existing_key() {
    LRUCache<std::string, int> cache(3);
    cache.put("a", 1);
    cache.put("b", 2);
    cache.put("a", 10);                 // update: no growth, 'a' -> MRU
    assert(cache.get("a") == 10);
    assert(cache.size() == 2);
    cache.put("c", 3);                  // order: c, a, b
    cache.put("d", 4);                  // evicts 'b' (LRU)
    assert(!cache.get("b").has_value());
    assert(cache.get("a") == 10);
    assert(cache.get("c") == 3);
    assert(cache.get("d") == 4);
    assert(cache.size() == 3);
}

void test_erase() {
    LRUCache<std::string, int> cache(3);
    cache.put("a", 1);
    cache.put("b", 2);
    cache.put("c", 3);
    assert(cache.erase("a"));
    assert(!cache.get("a").has_value());
    assert(cache.get("b") == 2);
    assert(cache.get("c") == 3);
    assert(!cache.erase("a"));          // already gone
    assert(cache.size() == 2);
}

void test_concurrent_access() {
    LRUCache<int, int> cache(100);
    constexpr int numThreads = 4;
    constexpr int ops = 20000;
    std::vector<std::thread> threads;
    for (int t = 0; t < numThreads; ++t) {
        threads.emplace_back([&cache, t]() {
            for (int i = 0; i < ops; ++i) {
                int key = (t * ops + i) % 200;   // value always equals key
                cache.put(key, key);
                (void)cache.get(key);
                if (i % 3 == 0) cache.erase(key);
            }
        });
    }
    for (auto& th : threads) th.join();
    assert(cache.size() <= 100);
    for (int k = 0; k < 200; ++k) {              // invariant: value == key
        auto v = cache.get(k);
        if (v.has_value()) assert(*v == k);
    }
}

int main() {
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_concurrent_access();
    std::cout << "All tests passed.\n";
    return 0;
}
