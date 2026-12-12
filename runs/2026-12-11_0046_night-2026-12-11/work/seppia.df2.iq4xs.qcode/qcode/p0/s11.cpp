#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <thread>
#include <unordered_map>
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
            // Update existing value and move to front
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        // Evict if at capacity
        if (list_.size() >= capacity_) {
            auto back = list_.back();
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
        return map_.size();
    }

private:
    std::size_t capacity_;
    std::mutex mutable mutex_;
    std::list<std::pair<K, V>> list_; // front = MRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Test basic get/put
    {
        LRUCache<int, std::string> cache(2);
        cache.put(1, "one");
        cache.put(2, "two");
        assert(cache.get(1).value() == "one");
        assert(cache.get(2).value() == "two");
        assert(!cache.get(3).has_value());
    }

    // Test eviction order (LRU eviction)
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        // Access 1 to make it MRU, then insert 4 which should evict 2 (LRU)
        assert(cache.get(1).value() == 10);
        cache.put(4, 40);
        assert(cache.get(1).value() == 10);  // still present
        assert(!cache.get(2).has_value());   // evicted
        assert(cache.get(3).value() == 30);  // still present
        assert(cache.get(4).value() == 40);  // still present
    }

    // Test update of existing key (no eviction, moves to MRU)
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(1, 999); // update, should not evict
        assert(cache.get(1).value() == 999);
        assert(cache.get(2).value() == 200);
        assert(cache.size() == 2);
        // After updating 1, 2 becomes LRU. Adding 3 should evict 2.
        cache.put(3, 300);
        assert(cache.get(1).value() == 999);
        assert(!cache.get(2).has_value());
        assert(cache.get(3).value() == 300);
    }

    // Test erase
    {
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
    }

    // Test eviction of oldest when updating doesn't happen but capacity exceeded
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.put(3, 3); // evicts 1
        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == 2);
        assert(cache.get(3).value() == 3);
    }

    // Concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        constexpr int numThreads = 4;
        constexpr int opsPerThread = 1000;

        std::thread threads[numThreads];
        for (int t = 0; t < numThreads; ++t) {
            threads[t] = std::thread([&cache, t]() {
                for (int i = 0; i < opsPerThread; ++i) {
                    int key = (t * opsPerThread + i) % 100;
                    cache.put(key, t * 10000 + i);
                    cache.get(key);
                    if (i % 7 == 0) {
                        cache.erase(key);
                    }
                }
            });
        }
        for (auto& th : threads) th.join();
        // If we reach here without crashing/deadlock, concurrency test passes
        assert(cache.size() <= 50);
    }

    std::cout << "All tests passed!" << std::endl;
    return 0;
}
