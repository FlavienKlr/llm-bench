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
        order_.splice(order_.begin(), order_, it->second.second);
        return it->second.first;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second.first = value;
            order_.splice(order_.begin(), order_, it->second.second);
            return;
        }
        if (order_.size() >= capacity_) {
            auto& back = order_.back();
            map_.erase(back.first);
            order_.pop_back();
        }
        order_.emplace_front(key, value);
        map_[key] = {value, order_.begin()};
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second.second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.size();
    }

private:
    struct Entry { V first; std::list<std::pair<K, V>>::iterator second; };
    std::size_t capacity_;
    mutable std::mutex mutex_;
    std::list<std::pair<K, V>> order_; // front = MRU, back = LRU
    std::unordered_map<K, Entry> map_;
};

int main() {
    // Test 1: Basic put/get
    {
        LRUCache<int, std::string> cache(3);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(3, "three");
        assert(cache.get(1) == "one");
        assert(cache.get(2) == "two");
        assert(cache.get(3) == "three");
        assert(cache.get(4) == std::nullopt);
    }

    // Test 2: Eviction order (LRU evicted first)
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(3, 300);
        // Access key 1 to make it recently used; now LRU is key 2
        cache.get(1);
        cache.put(4, 400); // evicts key 2
        assert(cache.get(1) == 100);
        assert(cache.get(2) == std::nullopt);
        assert(cache.get(3) == 300);
        assert(cache.get(4) == 400);
    }

    // Test 3: Update existing key (no eviction, updates MRU position)
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(1, 11); // update, 1 becomes MRU
        cache.put(3, 30); // evicts 2 (LRU)
        assert(cache.get(1) == 11);
        assert(cache.get(2) == std::nullopt);
        assert(cache.get(3) == 30);
    }

    // Test 4: Erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        assert(cache.erase(1));
        assert(!cache.erase(1)); // already erased
        assert(cache.get(1) == std::nullopt);
        assert(cache.get(2) == 20);
        assert(cache.size() == 1);
    }

    // Test 5: Capacity eviction cascade
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.put(3, 3); // evicts 1
        cache.put(4, 4); // evicts 2
        assert(cache.get(1) == std::nullopt);
        assert(cache.get(2) == std::nullopt);
        assert(cache.get(3) == 3);
        assert(cache.get(4) == 4);
    }

    // Test 6: Concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        constexpr int numThreads = 4;
        constexpr int opsPerThread = 1000;

        std::thread threads[numThreads];
        for (int t = 0; t < numThreads; ++t) {
            threads[t] = std::thread([&cache, t]() {
                for (int i = 0; i < opsPerThread; ++i) {
                    int key = (t * opsPerThread + i) % 200;
                    cache.put(key, key * 10);
                    cache.get(key);
                    if (i % 7 == 0) cache.erase(key + 1);
                }
            });
        }
        for (auto& th : threads) th.join();
        // Just verify cache is in consistent state
        assert(cache.size() <= 50);
    }

    std::cout << "All tests passed.\n";
    return 0;
}
