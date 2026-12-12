#include <cassert>
#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <iostream>
#include <thread>
#include <vector>
#include <string>

template<typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) {
            return std::nullopt;
        }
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
            auto last = std::prev(list_.end());
            map_.erase(last->first);
            list_.pop_back();
        }
        // Insert new entry at front
        list_.emplace_front(key, value);
        map_[key] = list_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) {
            return false;
        }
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
    std::list<std::pair<K, V>> list_;  // front = most recently used
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
    mutable std::mutex mutex_;
};

void testBasicGetPut() {
    LRUCache<int, std::string> cache(3);
    assert(!cache.get(1).has_value());
    cache.put(1, "one");
    assert(cache.get(1).value() == "one");
    assert(cache.size() == 1);
    std::cout << "testBasicGetPut passed\n";
}

void testEvictionOrder() {
    LRUCache<int, int> cache(3);
    cache.put(1, 100);
    cache.put(2, 200);
    cache.put(3, 300);
    // Access key 1 to make it recently used
    assert(cache.get(1).value() == 100);
    // Insert 4 — should evict key 2 (least recently used)
    cache.put(4, 400);
    assert(!cache.get(2).has_value());  // evicted
    assert(cache.get(1).value() == 100);
    assert(cache.get(3).value() == 300);
    assert(cache.get(4).value() == 400);
    assert(cache.size() == 3);
    std::cout << "testEvictionOrder passed\n";
}

void testUpdateExistingKey() {
    LRUCache<int, int> cache(2);
    cache.put(1, 10);
    cache.put(2, 20);
    // Update key 1 — should not evict, should move to front
    cache.put(1, 99);
    assert(cache.get(1).value() == 99);
    assert(cache.size() == 2);
    // Now insert 3, should evict key 2 (LRU)
    cache.put(3, 30);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 99);
    assert(cache.get(3).value() == 30);
    std::cout << "testUpdateExistingKey passed\n";
}

void testErase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.erase(2) == true);
    assert(!cache.contains(2));
    assert(cache.size() == 2);
    // Erasing non-existent key
    assert(cache.erase(99) == false);
    // Re-insert and verify eviction still works
    cache.put(4, 40);
    assert(cache.size() == 3);
    // After erase of 2, LRU order (most recent first): 3, 1, 4
    // Inserting 5 should evict 1
    cache.put(5, 50);
    assert(!cache.get(1).has_value());
    std::cout << "testErase passed\n";
}

void testCapacityOne() {
    LRUCache<int, int> cache(1);
    cache.put(1, 100);
    assert(cache.get(1).value() == 100);
    cache.put(2, 200);
    assert(!cache.get(1).has_value());
    assert(cache.get(2).value() == 200);
    std::cout << "testCapacityOne passed\n";
}

void testConcurrentAccess() {
    LRUCache<int, int> cache(50);
    constexpr int numThreads = 4;
    constexpr int iterations = 1000;

    // Pre-fill cache
    for (int i = 0; i < 50; ++i) {
        cache.put(i, i * 10);
    }

    std::vector<std::thread> threads;
    for (int t = 0; t < numThreads; ++t) {
        threads.emplace_back([&cache, t]() {
            for (int i = 0; i < iterations; ++i) {
                int key = (t * iterations + i) % 100;
                cache.put(key, key * 10 + t);
                cache.get(key);
                if (i % 10 == 0) {
                    cache.erase(key);
                }
            }
        });
    }

    for (auto& t : threads) {
        t.join();
    }

    // Verify cache is in a valid state
    assert(cache.size() <= 50);
    std::cout << "testConcurrentAccess passed\n";
}

void testConcurrentEviction() {
    LRUCache<int, std::string> cache(10);
    constexpr int numThreads = 4;

    std::vector<std::thread> threads;
    for (int t = 0; t < numThreads; ++t) {
        threads.emplace_back([&cache, t]() {
            for (int i = 0; i < 500; ++i) {
                int key = i % 20;
                cache.put(key, "thread" + std::to_string(t) + "_val" + std::to_string(i));
                auto val = cache.get(key);
                // Just verify no crash; value could be anything due to concurrency
                (void)val;
            }
        });
    }

    for (auto& t : threads) {
        t.join();
    }

    assert(cache.size() <= 10);
    std::cout << "testConcurrentEviction passed\n";
}

int main() {
    testBasicGetPut();
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testCapacityOne();
    testConcurrentAccess();
    testConcurrentEviction();
    std::cout << "All tests passed!\n";
    return 0;
}
