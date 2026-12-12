#include <cassert>
#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <thread>
#include <iostream>

template <typename K, typename V>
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
        // Insert at front
        list_.push_front({key, value});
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

    std::size_t size() {
        std::lock_guard<std::mutex> lock(mutex_);
        return list_.size();
    }

private:
    std::size_t capacity_;
    std::mutex mutex_;
    std::list<std::pair<K, V>> list_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

// --- Unit Tests ---

void testBasicGetPut() {
    LRUCache<int, std::string> cache(3);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");

    assert(cache.get(1).value() == "one");
    assert(cache.get(2).value() == "two");
    assert(cache.get(3).value() == "three");
    assert(!cache.get(4).has_value());

    std::cout << "  testBasicGetPut passed\n";
}

void testEvictionOrder() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);

    // Access 1 to make it recently used
    cache.get(1);

    // Insert 4, should evict 2 (least recently used)
    cache.put(4, 40);

    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);

    std::cout << "  testEvictionOrder passed\n";
}

void testUpdateExistingKey() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);

    // Update key 1 — should not increase size
    cache.put(1, 100);
    assert(cache.size() == 3);
    assert(cache.get(1).value() == 100);

    // Updating 1 makes it most recently used; inserting 4 evicts 2
    cache.put(4, 40);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 100);
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);

    std::cout << "  testUpdateExistingKey passed\n";
}

void testErase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);

    assert(cache.erase(2) == true);
    assert(!cache.get(2).has_value());
    assert(cache.size() == 2);

    // Erasing non-existent key returns false
    assert(cache.erase(99) == false);

    // After erase, eviction still works correctly
    cache.put(4, 40);
    cache.put(5, 50);
    // Cache had {1,3}, adding 4 and 5 should evict 1 then 3
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
    assert(cache.get(5).value() == 50);

    std::cout << "  testErase passed\n";
}

void testConcurrentAccess() {
    LRUCache<int, int> cache(50);
    constexpr int numThreads = 4;
    constexpr int opsPerThread = 10000;

    std::thread workers[numThreads];
    for (int t = 0; t < numThreads; ++t) {
        workers[t] = std::thread([&cache, t]() {
            for (int i = 0; i < opsPerThread; ++i) {
                int key = (t * opsPerThread + i) % 100;
                cache.put(key, key * 10 + t);
                cache.get(key);
                if (i % 5 == 0) {
                    cache.erase(key);
                }
            }
        });
    }
    for (auto& w : workers) w.join();

    // Cache should still be valid after concurrent ops
    assert(cache.size() <= 50);
    std::cout << "  testConcurrentAccess passed\n";
}

void testCapacityOne() {
    LRUCache<int, int> cache(1);
    cache.put(1, 10);
    assert(cache.get(1).value() == 10);
    cache.put(2, 20);
    assert(!cache.get(1).has_value());
    assert(cache.get(2).value() == 20);

    std::cout << "  testCapacityOne passed\n";
}

int main() {
    std::cout << "Running LRU Cache unit tests:\n";
    testBasicGetPut();
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testCapacityOne();
    testConcurrentAccess();
    std::cout << "All tests passed!\n";
    return 0;
}
