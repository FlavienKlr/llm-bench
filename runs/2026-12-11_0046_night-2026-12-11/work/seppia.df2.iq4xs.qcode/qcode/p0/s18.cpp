#include <cassert>
#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <thread>
#include <string>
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
        order_.splice(order_.begin(), order_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        // Evict if at capacity
        if (order_.size() >= capacity_) {
            auto& back = order_.back();
            map_.erase(back.first);
            order_.pop_back();
        }
        // Insert new at front
        order_.emplace_front(key, value);
        map_[key] = order_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.size();
    }

private:
    std::size_t capacity_;
    std::mutex mutex_;
    std::list<std::pair<K, V>> order_; // front = MRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

void test_basic_eviction() {
    LRUCache<int, std::string> cache(3);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");
    assert(cache.get(1).value() == "one");
    // Access order: 2, 3, 1 (1 was just accessed)
    // Adding 4 should evict 2 (LRU)
    cache.put(4, "four");
    assert(!cache.get(2).has_value());
    assert(cache.get(3).value() == "three");
    assert(cache.get(1).value() == "one");
    assert(cache.get(4).value() == "four");
    std::cout << "PASS: test_basic_eviction\n";
}

void test_update_existing_key() {
    LRUCache<int, int> cache(2);
    cache.put(1, 100);
    cache.put(2, 200);
    cache.put(1, 999); // Update key 1
    assert(cache.get(1).value() == 999);
    // 1 is now MRU, 2 is LRU
    cache.put(3, 300); // Evicts 2
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 999);
    assert(cache.size() == 2);
    std::cout << "PASS: test_update_existing_key\n";
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.erase(2));
    assert(!cache.get(2).has_value());
    assert(!cache.erase(2)); // already erased
    assert(cache.size() == 2);
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
    // Refill after erase
    cache.put(4, 40);
    assert(cache.size() == 3);
    std::cout << "PASS: test_erase\n";
}

void test_concurrent_access() {
    LRUCache<int, int> cache(50);
    constexpr int numThreads = 4;
    constexpr int opsPerThread = 1000;

    std::thread threads[numThreads];
    for (int t = 0; t < numThreads; ++t) {
        threads[t] = std::thread([&cache, t]() {
            for (int i = 0; i < opsPerThread; ++i) {
                int key = (t * opsPerThread + i) % 100;
                cache.put(key, key * 10);
                cache.get(key);
                if (i % 7 == 0) {
                    cache.erase(key + 1);
                }
            }
        });
    }
    for (int t = 0; t < numThreads; ++t) {
        threads[t].join();
    }
    // Verify consistency: size never exceeds capacity
    assert(cache.size() <= 50);
    std::cout << "PASS: test_concurrent_access\n";
}

int main() {
    test_basic_eviction();
    test_update_existing_key();
    test_erase();
    test_concurrent_access();
    std::cout << "All tests passed.\n";
    return 0;
}
