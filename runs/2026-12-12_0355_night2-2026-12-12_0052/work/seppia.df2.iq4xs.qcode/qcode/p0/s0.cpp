#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <thread>
#include <unordered_map>
#include <iostream>
#include <string>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    // Returns pointer to value if key exists, nullptr otherwise.
    // Marks the key as most-recently-used.
    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        list_.splice(list_.begin(), list_, it->second);
        return it->second->second;
    }

    // Inserts or updates a key-value pair. Evicts LRU if capacity exceeded.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        // Evict if at capacity
        if (map_.size() >= capacity_ && capacity_ > 0) {
            map_.erase(list_.back().first);
            list_.pop_back();
        }
        // Insert new entry at front
        list_.emplace_front(key, value);
        map_[key] = list_.begin();
    }

    // Returns true if key was found and removed.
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

    std::size_t capacity() const { return capacity_; }

private:
    std::size_t capacity_;
    std::list<std::pair<K, V>> list_;  // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
    mutable std::mutex mutex_;
};

// ---- Unit Tests ----

void test_basic_get_put() {
    LRUCache<int, std::string> cache(2);
    cache.put(1, "one");
    cache.put(2, "two");
    assert(cache.get(1).value() == "one");
    assert(cache.get(2).value() == "two");
    assert(!cache.get(3).has_value());
    std::cout << "  PASS: test_basic_get_put\n";
}

void test_eviction_order() {
    LRUCache<int, int> cache(3);
    cache.put(1, 100);
    cache.put(2, 200);
    cache.put(3, 300);
    // Access 1 to make it recently used; 2 becomes LRU
    assert(cache.get(1).value() == 100);
    // Insert 4 -> evicts 2 (LRU)
    cache.put(4, 400);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 100);
    assert(cache.get(3).value() == 300);
    assert(cache.get(4).value() == 400);
    std::cout << "  PASS: test_eviction_order\n";
}

void test_update_existing_key() {
    LRUCache<int, int> cache(2);
    cache.put(1, 10);
    cache.put(2, 20);
    // Update 1 without evicting
    cache.put(1, 99);
    assert(cache.size() == 2);
    assert(cache.get(1).value() == 99);
    assert(cache.get(2).value() == 20);
    std::cout << "  PASS: test_update_existing_key\n";
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 1);
    cache.put(2, 2);
    cache.put(3, 3);
    assert(cache.erase(2) == true);
    assert(!cache.get(2).has_value());
    assert(cache.size() == 2);
    assert(cache.erase(99) == false);
    // After erase, insertion order for eviction: 1 and 3 remain, 3 is MRU
    cache.put(4, 4);
    assert(!cache.get(1).has_value()); // 1 is LRU after accesses above
    std::cout << "  PASS: test_erase\n";
}

void test_eviction_after_get() {
    LRUCache<int, int> cache(2);
    cache.put(1, 1);
    cache.put(2, 2);
    // get(1) makes 2 the LRU
    cache.get(1);
    cache.put(3, 3);
    // 2 should be evicted
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 1);
    assert(cache.get(3).value() == 3);
    std::cout << "  PASS: test_eviction_after_get\n";
}

void test_concurrent_access() {
    LRUCache<int, int> cache(50);
    constexpr int kNumThreads = 4;
    constexpr int kOpsPerThread = 1000;

    std::thread threads[kNumThreads];
    for (int t = 0; t < kNumThreads; ++t) {
        threads[t] = std::thread([&cache, t]() {
            for (int i = 0; i < kOpsPerThread; ++i) {
                int key = (t * kOpsPerThread + i) % 200;
                cache.put(key, key * 10 + t);
                cache.get(key);
                if (i % 7 == 0) cache.erase(key);
            }
        });
    }
    for (auto& th : threads) th.join();

    // Cache should still be valid (size <= capacity)
    assert(cache.size() <= cache.capacity());
    std::cout << "  PASS: test_concurrent_access\n";
}

void test_capacity_one() {
    LRUCache<int, int> cache(1);
    cache.put(1, 100);
    assert(cache.get(1).value() == 100);
    cache.put(2, 200); // evicts 1
    assert(!cache.get(1).has_value());
    assert(cache.get(2).value() == 200);
    std::cout << "  PASS: test_capacity_one\n";
}

int main() {
    std::cout << "Running LRUCache unit tests...\n";
    test_basic_get_put();
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_eviction_after_get();
    test_capacity_one();
    test_concurrent_access();
    std::cout << "All tests passed!\n";
    return 0;
}
