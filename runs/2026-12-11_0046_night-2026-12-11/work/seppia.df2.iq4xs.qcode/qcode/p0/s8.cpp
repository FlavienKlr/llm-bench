#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>
#include <iostream>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t cap) : capacity_(cap) {}

    std::optional<V> get(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        items_.splice(items_.begin(), items_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing key
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        if (items_.size() == capacity_) {
            // Evict least recently used
            map_.erase(items_.back().first);
            items_.pop_back();
        }
        items_.push_front({key, value});
        map_[key] = items_.begin();
    }

    bool erase(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock lock(mu_);
        return map_.size();
    }

    std::size_t capacity() const { return capacity_; }

private:
    std::size_t capacity_;
    mutable std::shared_mutex mu_;
    std::list<std::pair<K, V>> items_; // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

// --------------- Unit Tests ---------------

void testBasicGetPut() {
    LRUCache<int, std::string> cache(3);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");
    assert(cache.get(1).value() == "one");
    assert(cache.get(2).value() == "two");
    assert(cache.get(3).value() == "three");
    assert(!cache.get(4).has_value());
    assert(cache.size() == 3);
}

void testEvictionOrder() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    // Access 1 so order becomes: 1(MRU), 3, 2(LRU)
    cache.get(1);
    // Insert 4 evicts LRU which is 2
    cache.put(4, 40);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
    assert(cache.size() == 3);
}

void testUpdateExistingKey() {
    LRUCache<int, int> cache(2);
    cache.put(1, 100);
    cache.put(2, 200);
    // Update key 1 (brings to front)
    cache.put(1, 999);
    assert(cache.get(1).value() == 999);
    // Insert 3 should evict 2 (LRU)
    cache.put(3, 300);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 999);
    assert(cache.get(3).value() == 300);
}

void testErase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.erase(2));
    assert(!cache.get(2).has_value());
    assert(!cache.erase(99)); // non-existent
    assert(cache.size() == 2);
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
}

void testEvictionWithAccess() {
    LRUCache<int, int> cache(2);
    cache.put(1, 1);
    cache.put(2, 2);
    cache.get(1);  // 1 becomes MRU, 2 is LRU
    cache.put(3, 3); // evicts 2
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 1);
    assert(cache.get(3).value() == 3);
}

void testConcurrentAccess() {
    LRUCache<int, int> cache(50);
    constexpr int numThreads = 4;
    constexpr int opsPerThread = 1000;

    std::thread threads[numThreads];
    for (int t = 0; t < numThreads; ++t) {
        threads[t] = std::thread([&cache, t]() {
            for (int i = 0; i < opsPerThread; ++i) {
                int key = (t * opsPerThread + i) % 200;
                cache.put(key, key * 10);
                cache.get(key);
                if (i % 5 == 0) {
                    cache.erase(key + 1);
                }
            }
        });
    }
    for (auto& th : threads) th.join();
    // Should not crash and size should be within capacity
    assert(cache.size() <= 50);
}

int main() {
    testBasicGetPut();
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testEvictionWithAccess();
    testConcurrentAccess();
    std::cout << "All tests passed!\n";
    return 0;
}
