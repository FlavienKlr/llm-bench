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
        order_.splice(order_.begin(), order_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (order_.size() >= capacity_) {
            auto& back = order_.back();
            map_.erase(back.first);
            order_.pop_back();
        }
        order_.push_front({key, value});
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

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.size();
    }

    // Returns keys from most-recently-used to least-recently-used
    std::vector<K> keys_mru_to_lru() {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<K> result;
        for (auto& item : order_) result.push_back(item.first);
        return result;
    }

private:
    std::size_t capacity_;
    std::mutex mutable mutex_;
    std::list<std::pair<K, V>> order_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Test basic put and get
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(3, 300);
        assert(cache.get(1).value() == 100);
        assert(cache.get(2).value() == 200);
        assert(cache.get(3).value() == 300);
        assert(!cache.get(99).has_value());
    }

    // Test eviction order (LRU eviction)
    {
        LRUCache<int, std::string> cache(3);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(3, "three");
        // Access key 1 to make it recently used
        cache.get(1);
        // Insert 4, should evict key 2 (LRU)
        cache.put(4, "four");
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == "one");
        assert(cache.get(3).value() == "three");
        assert(cache.get(4).value() == "four");
        assert(cache.size() == 3);
    }

    // Test multiple evictions
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.get(1);       // 1 is now MRU, 2 is LRU
        cache.put(3, 3);    // evicts 2
        assert(!cache.get(2).has_value());
        cache.get(3);       // 3 MRU, 1 LRU
        cache.put(4, 4);    // evicts 1
        assert(!cache.get(1).has_value());
        assert(cache.get(3).value() == 3);
        assert(cache.get(4).value() == 4);
    }

    // Test update of existing key
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        cache.put(1, 99); // update
        assert(cache.get(1).value() == 99);
        assert(cache.size() == 3);
        // After updating 1, it becomes MRU
        cache.put(4, 40); // should evict 2 (LRU)
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 99);
        assert(cache.get(3).value() == 30);
        assert(cache.get(4).value() == 40);
    }

    // Test erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2) == true);
        assert(cache.size() == 2);
        assert(!cache.get(2).has_value());
        assert(cache.erase(99) == false);
        cache.put(4, 40); // no eviction needed, size=3
        assert(cache.size() == 3);
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
        assert(cache.get(4).value() == 40);
    }

    // Test eviction order with MRU/LRU listing
    {
        LRUCache<int, int> cache(4);
        cache.put(1, 1); cache.put(2, 2); cache.put(3, 3); cache.put(4, 4);
        cache.get(4); cache.get(3);
        auto keys = cache.keys_mru_to_lru();
        assert(keys.size() == 4);
        assert(keys[0] == 3);
        assert(keys[1] == 4);
        assert(keys[2] == 2);
        assert(keys[3] == 1);
    }

    // Test concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        constexpr int numThreads = 4;
        constexpr int opsPerThread = 1000;

        std::vector<std::thread> threads;
        for (int t = 0; t < numThreads; ++t) {
            threads.emplace_back([&cache, t]() {
                for (int i = 0; i < opsPerThread; ++i) {
                    int key = (t * opsPerThread + i) % 100;
                    cache.put(key, key * 10);
                    cache.get(key);
                    if (i % 10 == 0) {
                        cache.erase(key + 1);
                    }
                }
            });
        }
        for (auto& th : threads) th.join();
        // If we reach here without crashing or data corruption, concurrency works
        assert(cache.size() <= 50);
    }

    // Test capacity=1
    {
        LRUCache<int, int> cache(1);
        cache.put(1, 10);
        assert(cache.get(1).value() == 10);
        cache.put(2, 20);
        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == 20);
    }

    std::cout << "All tests passed.\n";
    return 0;
}
