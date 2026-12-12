#include <cassert>
#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <iostream>
#include <thread>
#include <vector>
#include <string>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    // Returns pointer to value if key exists, nullptr otherwise.
    // Moves key to most-recently-used position.
    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        list_.splice(list_.begin(), list_, it->second);
        return it->second->second;
    }

    // Insert or update key-value pair. Evicts LRU item if capacity exceeded.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing key's value
            it->second->second = value;
            // Move to front
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        // Evict if at capacity
        if (list_.size() >= capacity_ && capacity_ > 0) {
            auto& back = list_.back();
            map_.erase(back.first);
            list_.pop_back();
        }
        if (capacity_ == 0) return;
        // Insert at front
        list_.emplace_front(key, value);
        map_[key] = list_.begin();
    }

    // Erase a key. Returns true if key was found and erased.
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

    bool empty() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.empty();
    }

    void clear() {
        std::lock_guard<std::mutex> lock(mutex_);
        list_.clear();
        map_.clear();
    }

private:
    std::size_t capacity_;
    std::mutex mutable mutex_;
    std::list<std::pair<K, V>> list_;  // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

// ─── Unit Tests ───────────────────────────────────────────────────────────────

void test_basic_get_put() {
    LRUCache<int, std::string> cache(3);
    assert(cache.empty());

    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");
    assert(cache.size() == 3);

    auto v = cache.get(1);
    assert(v.has_value() && *v == "one");
    v = cache.get(2);
    assert(v.has_value() && *v == "two");
    v = cache.get(3);
    assert(v.has_value() && *v == "three");

    auto miss = cache.get(99);
    assert(!miss.has_value());
    std::cout << "  PASS: test_basic_get_put\n";
}

void test_eviction_order() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);

    // Access key 1 to make it MRU; eviction order now: 2(LRU), 3, 1(MRU)
    cache.get(1);

    // Insert 4 → evicts key 2 (LRU)
    cache.put(4, 40);
    assert(cache.size() == 3);
    assert(!cache.get(2).has_value());    // evicted
    assert(cache.get(1).has_value());
    assert(cache.get(3).has_value());
    assert(cache.get(4).has_value());

    // Insert 5 → evicts key 3 (now LRU)
    cache.put(5, 50);
    assert(cache.size() == 3);
    assert(!cache.get(3).has_value());    // evicted
    assert(cache.get(1).has_value());
    assert(cache.get(4).has_value());
    assert(cache.get(5).has_value());

    std::cout << "  PASS: test_eviction_order\n";
}

void test_update_existing_key() {
    LRUCache<int, int> cache(2);
    cache.put(1, 100);
    cache.put(2, 200);

    // Update key 1 — should not increase size, should refresh MRU status
    cache.put(1, 999);
    assert(cache.size() == 2);
    assert(*cache.get(1) == 999);

    // Insert 3 → evicts key 2 (LRU), not key 1 (just updated)
    cache.put(3, 300);
    assert(cache.size() == 2);
    assert(cache.get(2) == std::nullopt);
    assert(*cache.get(1) == 999);
    assert(*cache.get(3) == 300);

    std::cout << "  PASS: test_update_existing_key\n";
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);

    assert(cache.erase(2) == true);
    assert(cache.size() == 2);
    assert(!cache.get(2).has_value());

    // Erase non-existent key
    assert(cache.erase(99) == false);
    assert(cache.size() == 2);

    // After erasing, key 1 is LRU; insert 4 should evict it
    cache.put(4, 40);
    assert(!cache.get(1).has_value());
    assert(*cache.get(3) == 30);
    assert(*cache.get(4) == 40);

    std::cout << "  PASS: test_erase\n";
}

void test_capacity_zero() {
    LRUCache<int, int> cache(0);
    cache.put(1, 10);
    assert(cache.size() == 0);
    assert(!cache.get(1).has_value());
    std::cout << "  PASS: test_capacity_zero\n";
}

void test_concurrent_access() {
    LRUCache<int, int> cache(50);
    constexpr int numThreads = 4;
    constexpr int opsPerThread = 2000;

    // Pre-populate
    for (int i = 0; i < 50; ++i) {
        cache.put(i, i * 10);
    }

    std::vector<std::thread> threads;
    for (int t = 0; t < numThreads; ++t) {
        threads.emplace_back([&cache, t]() {
            for (int i = 0; i < opsPerThread; ++i) {
                int key = (t * opsPerThread + i) % 100;
                if (i % 3 == 0) {
                    cache.put(key, i);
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

    // Cache should still be in a valid state (size within bounds)
    assert(cache.size() <= 50);
    std::cout << "  PASS: test_concurrent_access\n";
}

// ─── Main ─────────────────────────────────────────────────────────────────────

int main() {
    std::cout << "Running LRU Cache tests...\n";
    test_basic_get_put();
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_capacity_zero();
    test_concurrent_access();
    std::cout << "All tests passed!\n";
    return 0;
}
