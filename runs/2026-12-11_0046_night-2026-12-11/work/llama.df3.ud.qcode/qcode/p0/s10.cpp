#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>
#include <iostream>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // We need mutable access for list reorder, so promote to unique lock
        lock.unlock();
        std::unique_lock<std::shared_mutex> ulock(mutex_);
        it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second.orderIt);
        return it->second.value;
    }

    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second.value = value;
            order_.splice(order_.begin(), order_, it->second.orderIt);
            return;
        }
        if (map_.size() >= capacity_) {
            auto& back = order_.back();
            map_.erase(back.first);
            order_.pop_back();
        }
        order_.push_front({key, value});
        map_[key] = {order_.begin(), value};
        map_[key].orderIt = order_.begin();
    }

    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second.orderIt);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return map_.size();
    }

    std::size_t capacity() const { return capacity_; }

private:
    struct Entry {
        typename std::list<std::pair<K, V>>::iterator orderIt;
        V value;
    };
    std::size_t capacity_;
    mutable std::shared_mutex mutex_;
    std::list<std::pair<K, V>> order_; // front = MRU, back = LRU
    std::unordered_map<K, Entry> map_;
};

// --------------- Unit Tests ---------------

void test_basic_get_put() {
    LRUCache<std::string, int> cache(3);
    assert(!cache.get("a").has_value());
    cache.put("a", 1);
    cache.put("b", 2);
    assert(cache.get("a").value() == 1);
    assert(cache.get("b").value() == 2);
    assert(cache.size() == 2);
    std::cout << "  PASS: test_basic_get_put\n";
}

void test_eviction_order() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    // Access key 1 to make it MRU; key 2 becomes LRU
    assert(cache.get(1).value() == 10);
    // Insert key 4, should evict key 2 (LRU)
    cache.put(4, 40);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
    assert(cache.size() == 3);
    std::cout << "  PASS: test_eviction_order\n";
}

void test_update_existing_key() {
    LRUCache<int, std::string> cache(2);
    cache.put(1, "one");
    cache.put(2, "two");
    // Update key 1; it stays and becomes MRU
    cache.put(1, "ONE");
    assert(cache.size() == 2);
    assert(cache.get(1).value() == "ONE");
    // Insert key 3 evicts key 2 (now LRU)
    cache.put(3, "three");
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == "ONE");
    std::cout << "  PASS: test_update_existing_key\n";
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 100);
    cache.put(2, 200);
    cache.put(3, 300);
    assert(cache.erase(2));
    assert(!cache.get(2).has_value());
    assert(cache.size() == 2);
    assert(!cache.erase(99));
    // After erase, key 1 is LRU
    cache.put(4, 400);
    assert(!cache.get(1).has_value());
    std::cout << "  PASS: test_erase\n";
}

void test_concurrent_access() {
    LRUCache<int, int> cache(50);
    constexpr int numThreads = 4;
    constexpr int opsPerThread = 500;
    std::vector<std::thread> threads;

    for (int t = 0; t < numThreads; ++t) {
        threads.emplace_back([&cache, t]() {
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

    // Sanity: cache should not exceed capacity
    assert(cache.size() <= cache.capacity());
    std::cout << "  PASS: test_concurrent_access\n";
}

int main() {
    std::cout << "Running LRU Cache tests...\n";
    test_basic_get_put();
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_concurrent_access();
    std::cout << "All tests passed!\n";
    return 0;
}
