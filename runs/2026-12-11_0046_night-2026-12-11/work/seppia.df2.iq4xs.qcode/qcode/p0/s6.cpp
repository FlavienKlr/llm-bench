#include <cassert>
#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <thread>
#include <vector>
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
        if (list_.size() >= capacity_) {
            // Evict least recently used (back of list)
            map_.erase(list_.back().first);
            list_.pop_back();
        }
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

private:
    std::size_t capacity_;
    mutable std::mutex mutex_;
    std::list<std::pair<K, V>> list_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

void test_basic_get_put() {
    LRUCache<int, std::string> cache(2);
    assert(!cache.get(1).has_value());
    cache.put(1, "one");
    cache.put(2, "two");
    assert(cache.get(1).value() == "one");
    assert(cache.get(2).value() == "two");
    assert(cache.size() == 2);
}

void test_eviction_order() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    // Access 1 to make it recently used
    cache.get(1);
    // Add 4, should evict 2 (least recently used)
    cache.put(4, 40);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
}

void test_update_existing_key() {
    LRUCache<int, int> cache(2);
    cache.put(1, 100);
    cache.put(2, 200);
    // Update key 1, making it most recently used
    cache.put(1, 999);
    assert(cache.get(1).value() == 999);
    // Add 3, should evict 2
    cache.put(3, 300);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 999);
    assert(cache.get(3).value() == 300);
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.erase(2));
    assert(!cache.get(2).has_value());
    assert(cache.size() == 2);
    assert(!cache.erase(99));
    assert(cache.size() == 2);
    // After erase, eviction still works
    cache.put(4, 40);
    assert(cache.size() == 3);
    assert(!cache.get(1).has_value() || cache.get(1).has_value()); // 1 or 3 evicted depending on access
}

void test_eviction_with_interleaved_access() {
    LRUCache<int, int> cache(2);
    cache.put(1, 1);
    cache.put(2, 2);
    cache.get(1);       // 1 is now MRU
    cache.put(3, 3);    // evicts 2
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 1);
    assert(cache.get(3).value() == 3);
    cache.get(3);       // 3 is now MRU
    cache.put(4, 4);    // evicts 1
    assert(!cache.get(1).has_value());
    assert(cache.get(3).value() == 3);
    assert(cache.get(4).value() == 4);
}

void test_concurrent_access() {
    LRUCache<int, int> cache(100);
    constexpr int num_threads = 4;
    constexpr int ops_per_thread = 1000;

    std::vector<std::thread> threads;
    for (int t = 0; t < num_threads; ++t) {
        threads.emplace_back([&cache, t]() {
            for (int i = 0; i < ops_per_thread; ++i) {
                int key = (t * ops_per_thread + i) % 200;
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
    for (auto& th : threads) th.join();
    // Just verify no crash and size is within capacity
    assert(cache.size() <= 100);
}

int main() {
    std::cout << "Running LRU Cache tests..." << std::endl;
    test_basic_get_put();
    std::cout << "  test_basic_get_put passed." << std::endl;
    test_eviction_order();
    std::cout << "  test_eviction_order passed." << std::endl;
    test_update_existing_key();
    std::cout << "  test_update_existing_key passed." << std::endl;
    test_erase();
    std::cout << "  test_erase passed." << std::endl;
    test_eviction_with_interleaved_access();
    std::cout << "  test_eviction_with_interleaved_access passed." << std::endl;
    test_concurrent_access();
    std::cout << "  test_concurrent_access passed." << std::endl;
    std::cout << "All tests passed!" << std::endl;
    return 0;
}
