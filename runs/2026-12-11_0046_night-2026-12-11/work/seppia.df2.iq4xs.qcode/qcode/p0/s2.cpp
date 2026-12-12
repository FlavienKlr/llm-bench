#include <cassert>
#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <iostream>
#include <thread>
#include <string>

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
            // Update existing key, move to front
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
        // Insert new entry at front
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

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return list_.size();
    }

private:
    std::size_t capacity_;
    std::mutex mutable mutex_;
    std::list<std::pair<K, V>> list_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

void test_eviction_order() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    // Access key 1 to make it recently used, then evict key 2
    cache.get(1);
    cache.put(4, 40);  // evicts key 2 (LRU)
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
    std::cout << "PASS: eviction_order\n";
}

void test_update_existing_key() {
    LRUCache<int, std::string> cache(2);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(1, "ONE");  // update
    assert(cache.get(1).value() == "ONE");
    // Updating 1 should make 2 the LRU
    cache.put(3, "three");  // evicts 2
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == "ONE");
    assert(cache.get(3).value() == "three");
    std::cout << "PASS: update_existing_key\n";
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 100);
    cache.put(2, 200);
    cache.put(3, 300);
    assert(cache.erase(2) == true);
    assert(!cache.get(2).has_value());
    assert(cache.size() == 2);
    assert(cache.erase(99) == false);  // non-existent key
    cache.put(4, 400);
    // Now we have 1,3,4 at capacity; nothing should be evicted yet
    assert(cache.size() == 3);
    std::cout << "PASS: erase\n";
}

void test_concurrent_access() {
    LRUCache<int, int> cache(50);
    constexpr int num_threads = 4;
    constexpr int iterations = 500;

    std::thread workers[num_threads];
    for (int t = 0; t < num_threads; ++t) {
        workers[t] = std::thread([&cache, t]() {
            for (int i = 0; i < iterations; ++i) {
                int key = (t * 1000 + i) % 200;
                cache.put(key, i);
                auto val = cache.get(key);
                // val may or may not be present depending on interleaving
                (void)val;
                if (i % 7 == 0) cache.erase(key);
            }
        });
    }
    for (auto& w : workers) w.join();

    // Just verify the cache is still in valid state
    assert(cache.size() <= 50);
    std::cout << "PASS: concurrent_access\n";
}

int main() {
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_concurrent_access();
    std::cout << "All tests passed.\n";
    return 0;
}
