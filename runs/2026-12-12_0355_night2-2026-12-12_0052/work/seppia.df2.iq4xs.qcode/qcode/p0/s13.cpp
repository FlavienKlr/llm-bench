#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <cassert>
#include <thread>
#include <string>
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

    std::size_t size() {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.size();
    }

private:
    std::size_t capacity_;
    std::mutex mutex_;
    std::list<std::pair<K, V>> list_; // front = most recently used
    std::unordered_map<K, decltype(list_)::iterator> map_;
};

// --------------- Unit Tests ---------------

void test_eviction_order() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    // Access key 1 to make it recently used
    assert(cache.get(1).value() == 10);
    // Insert 4 -> should evict LRU which is key 2
    cache.put(4, 40);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
    assert(cache.size() == 3);
    std::cout << "  test_eviction_order PASSED\n";
}

void test_update_existing_key() {
    LRUCache<int, std::string> cache(2);
    cache.put(1, "a");
    cache.put(2, "b");
    // Update key 1
    cache.put(1, "updated");
    assert(cache.get(1).value() == "updated");
    assert(cache.get(2).value() == "b");
    assert(cache.size() == 2);
    // Update should count as recent use for eviction order
    cache.put(3, "c"); // should evict 2
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == "updated");
    assert(cache.get(3).value() == "c");
    std::cout << "  test_update_existing_key PASSED\n";
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    // Erase existing key
    assert(cache.erase(2) == true);
    assert(!cache.get(2).has_value());
    assert(cache.size() == 2);
    // Erase non-existing key
    assert(cache.erase(99) == false);
    assert(cache.size() == 2);
    // After erase, insert new; LRU should be key 1 (oldest)
    cache.put(4, 40); // evict 1 (oldest)
    assert(!cache.get(1).has_value());
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
    std::cout << "  test_erase PASSED\n";
}

void test_concurrent_access() {
    LRUCache<int, int> cache(50);
    constexpr int num_threads = 4;
    constexpr int ops_per_thread = 5000;

    std::thread threads[num_threads];
    for (int t = 0; t < num_threads; ++t) {
        threads[t] = std::thread([&cache, t]() {
            for (int i = 0; i < ops_per_thread; ++i) {
                int key = (t * ops_per_thread + i) % 100;
                cache.put(key, key * 10 + t);
                cache.get(key);
                if (i % 7 == 0) {
                    cache.erase(key);
                }
            }
        });
    }
    for (int t = 0; t < num_threads; ++t) {
        threads[t].join();
    }
    // Basic sanity: size should not exceed capacity
    assert(cache.size() <= 50);
    std::cout << "  test_concurrent_access PASSED\n";
}

int main() {
    std::cout << "Running LRUCache tests...\n";
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_concurrent_access();
    std::cout << "All tests passed!\n";
    return 0;
}
