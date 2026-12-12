#include <cassert>
#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <thread>
#include <iostream>

template<typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        list_.splice(list_.begin(), list_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing key
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        // Evict if at capacity
        if (list_.size() >= capacity_) {
            auto& back = list_.back();
            map_.erase(back.first);
            list_.pop_back();
        }
        // Insert new key at front
        list_.emplace_front(key, value);
        map_[key] = list_.begin();
    }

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
        return list_.size();
    }

    bool contains(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.find(key) != map_.end();
    }

private:
    std::size_t capacity_;
    std::mutex mutable mutex_;
    std::list<std::pair<K, V>> list_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

void testBasicGetPut() {
    LRUCache<int, std::string> cache(3);
    assert(!cache.get(1).has_value());
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");
    assert(cache.get(1).value() == "one");
    assert(cache.get(2).value() == "two");
    assert(cache.get(3).value() == "three");
    std::cout << "  testBasicGetPut PASSED\n";
}

void testEvictionOrder() {
    LRUCache<int, int> cache(3);
    cache.put(1, 100);
    cache.put(2, 200);
    cache.put(3, 300);
    // Access key 1 to make it recently used
    cache.get(1);
    // Evict key 2 (least recently used)
    cache.put(4, 400);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 100);
    assert(cache.get(3).value() == 300);
    assert(cache.get(4).value() == 400);
    std::cout << "  testEvictionOrder PASSED\n";
}

void testUpdateExistingKey() {
    LRUCache<int, int> cache(2);
    cache.put(1, 10);
    cache.put(2, 20);
    // Update key 1 (should not evict, just update)
    cache.put(1, 99);
    assert(cache.get(1).value() == 99);
    assert(cache.get(2).value() == 20);
    assert(cache.size() == 2);
    std::cout << "  testUpdateExistingKey PASSED\n";
}

void testErase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.erase(2));
    assert(!cache.get(2).has_value());
    assert(!cache.erase(2)); // erase non-existent key
    assert(cache.size() == 2);
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
    std::cout << "  testErase PASSED\n";
}

void testEvictionMultiple() {
    LRUCache<int, int> cache(2);
    cache.put(1, 1);
    cache.put(2, 2);
    cache.put(3, 3); // evicts 1
    cache.put(4, 4); // evicts 2
    assert(!cache.get(1).has_value());
    assert(!cache.get(2).has_value());
    assert(cache.get(3).value() == 3);
    assert(cache.get(4).value() == 4);
    std::cout << "  testEvictionMultiple PASSED\n";
}

void testConcurrentAccess() {
    LRUCache<int, int> cache(50);
    constexpr int numThreads = 4;
    constexpr int opsPerThread = 1000;
    std::vector<std::thread> threads;

    for (int t = 0; t < numThreads; ++t) {
        threads.emplace_back([&cache, t]() {
            for (int i = 0; i < opsPerThread; ++i) {
                int key = (t * opsPerThread + i) % 200;
                if (i % 3 == 0) {
                    cache.put(key, key * 10);
                } else if (i % 3 == 1) {
                    cache.get(key);
                } else {
                    cache.erase(key);
                }
            }
        });
    }

    for (auto& th : threads) {
        th.join();
    }

    // Verify cache is in valid state after concurrent ops
    assert(cache.size() <= 50);
    // Do a final put/get to confirm no corruption
    cache.put(9999, 42);
    assert(cache.get(9999).value() == 42);
    std::cout << "  testConcurrentAccess PASSED\n";
}

void testCapacityOne() {
    LRUCache<int, int> cache(1);
    cache.put(1, 10);
    assert(cache.get(1).value() == 10);
    cache.put(2, 20); // evicts 1
    assert(!cache.get(1).has_value());
    assert(cache.get(2).value() == 20);
    std::cout << "  testCapacityOne PASSED\n";
}

int main() {
    std::cout << "Running LRU Cache unit tests...\n";
    testBasicGetPut();
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testEvictionMultiple();
    testCapacityOne();
    testConcurrentAccess();
    std::cout << "All tests PASSED.\n";
    return 0;
}
