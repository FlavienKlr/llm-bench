#include <cassert>
#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <iostream>
#include <thread>
#include <vector>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        items_.splice(items_.begin(), items_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing key, move to front
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        // Evict if at capacity
        if (items_.size() >= capacity_) {
            auto& back = items_.back();
            map_.erase(back.first);
            items_.pop_back();
        }
        // Insert at front
        items_.emplace_front(key, value);
        map_[key] = items_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return items_.size();
    }

private:
    std::size_t capacity_;
    std::mutex mutable mutex_;
    std::list<std::pair<K, V>> items_; // front = MRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

// ---- Unit Tests ----

void test_basic_get_put() {
    LRUCache<int, std::string> cache(2);
    assert(!cache.get(1).has_value());
    cache.put(1, "one");
    assert(cache.get(1).value() == "one");
    cache.put(2, "two");
    assert(cache.get(2).value() == "two");
    std::cout << "PASS: test_basic_get_put\n";
}

void test_eviction_order() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    // Access key 1 to make it recently used
    cache.get(1);
    // Insert 4, should evict key 2 (least recently used)
    cache.put(4, 40);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
    std::cout << "PASS: test_eviction_order\n";
}

void test_update_existing() {
    LRUCache<int, int> cache(2);
    cache.put(1, 100);
    cache.put(2, 200);
    // Update key 1 — should become MRU
    cache.put(1, 999);
    assert(cache.get(1).value() == 999);
    // Insert 3, evicts key 2 (LRU)
    cache.put(3, 300);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 999);
    std::cout << "PASS: test_update_existing\n";
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.erase(2));
    assert(!cache.get(2).has_value());
    assert(!cache.erase(99));
    assert(cache.size() == 2);
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
    std::cout << "PASS: test_erase\n";
}

void test_concurrent_access() {
    constexpr int NUM_THREADS = 4;
    constexpr int OPS_PER_THREAD = 500;
    LRUCache<int, int> cache(50);

    std::vector<std::thread> threads;
    for (int t = 0; t < NUM_THREADS; ++t) {
        threads.emplace_back([&cache, t]() {
            for (int i = 0; i < OPS_PER_THREAD; ++i) {
                int key = (t * OPS_PER_THREAD + i) % 200;
                if (i % 3 == 0) {
                    cache.get(key);
                } else if (i % 3 == 1) {
                    cache.put(key, key * 10);
                } else {
                    cache.erase(key);
                }
            }
        });
    }
    for (auto& th : threads) th.join();

    // Verify consistency: size must be within capacity
    assert(cache.size() <= 50);
    std::cout << "PASS: test_concurrent_access\n";
}

void test_capacity_one() {
    LRUCache<int, int> cache(1);
    cache.put(1, 10);
    assert(cache.get(1).value() == 10);
    cache.put(2, 20);
    assert(!cache.get(1).has_value());
    assert(cache.get(2).value() == 20);
    std::cout << "PASS: test_capacity_one\n";
}

int main() {
    test_basic_get_put();
    test_eviction_order();
    test_update_existing();
    test_erase();
    test_capacity_one();
    test_concurrent_access();
    std::cout << "All tests passed.\n";
    return 0;
}
