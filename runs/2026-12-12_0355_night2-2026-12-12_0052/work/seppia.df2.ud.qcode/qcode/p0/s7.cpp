#include <cassert>
#include <list>
#include <mutex>
#include <shared_mutex>
#include <thread>
#include <unordered_map>
#include <optional>
#include <string>
#include <iostream>

template<typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        order_.splice(order_.begin(), order_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing key, move to front
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (order_.size() == capacity_) {
            // Evict least recently used (back of list)
            map_.erase(order_.back().first);
            order_.pop_back();
        }
        order_.push_front({key, value});
        map_[key] = order_.begin();
    }

    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return map_.size();
    }

private:
    using ListEntry = std::pair<K, V>;
    std::size_t capacity_;
    mutable std::shared_mutex mutex_;
    std::list<ListEntry> order_;
    std::unordered_map<K, typename std::list<ListEntry>::iterator> map_;
};

int main() {
    // Test 1: Basic get/put
    {
        LRUCache<int, std::string> cache(3);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(3, "three");
        assert(cache.get(1).value() == "one");
        assert(cache.get(2).value() == "two");
        assert(cache.get(3).value() == "three");
        assert(!cache.get(4).has_value());
        assert(cache.size() == 3);
    }

    // Test 2: Eviction order (LRU)
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(3, 300);
        // Access key 1 to make it recently used
        cache.get(1);
        // Insert 4 — should evict key 2 (least recently used)
        cache.put(4, 400);
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 100);
        assert(cache.get(3).value() == 300);
        assert(cache.get(4).value() == 400);
        assert(cache.size() == 3);
    }

    // Test 3: Update existing key refreshes position
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        // Update key 1 — moves it to front
        cache.put(1, 99);
        // Insert 4 — should evict key 2
        cache.put(4, 40);
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 99);
        assert(cache.get(3).value() == 300 / 10); // 30
        assert(cache.get(4).value() == 40);
    }

    // Test 4: Erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2) == true);
        assert(!cache.get(2).has_value());
        assert(cache.erase(2) == false);
        assert(cache.size() == 2);
        cache.put(4, 40); // should not evict since size < capacity
        assert(cache.size() == 3);
    }

    // Test 5: Eviction chain
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.get(1);       // 1 is now most recently used
        cache.put(3, 3);    // evicts 2
        assert(!cache.get(2).has_value());
        cache.get(3);       // 3 is now most recently used
        cache.put(4, 4);    // evicts 1
        assert(!cache.get(1).has_value());
        assert(cache.get(3).value() == 3);
        assert(cache.get(4).value() == 4);
    }

    // Test 6: Concurrent access from 4 threads
    {
        LRUCache<int, int> cache(100);
        std::vector<std::thread> threads;
        for (int t = 0; t < 4; ++t) {
            threads.emplace_back([&cache, t]() {
                for (int i = 0; i < 1000; ++i) {
                    int key = t * 1000 + i;
                    cache.put(key, key * 2);
                    cache.get(key);
                    if (i % 10 == 0) {
                        cache.erase(key);
                    }
                }
            });
        }
        for (auto& th : threads) th.join();
        // Cache should not exceed capacity
        assert(cache.size() <= 100);
    }

    std::cout << "All tests passed.\n";
    return 0;
}
