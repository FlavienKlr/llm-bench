#include <list>
#include <vector>
#include <optional>
#include <cassert>
#include <shared_mutex>
#include <string>
#include <thread>
#include <iostream>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        list_.splice(list_.begin(), list_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        if (list_.size() >= capacity_) {
            auto last = std::prev(list_.end());
            map_.erase(last->first);
            list_.pop_back();
        }
        list_.emplace_front(key, value);
        map_[key] = list_.begin();
    }

    bool erase(const K& key) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second);
        map_.erase(it);
        return true;
    }

    size_t size() const {
        std::shared_lock lock(mutex_);
        return map_.size();
    }

private:
    size_t capacity_;
    std::shared_mutex mutex_;
    std::list<std::pair<K, V>> list_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Test basic put and get
    {
        LRUCache<int, std::string> cache(2);
        cache.put(1, "one");
        cache.put(2, "two");
        assert(cache.get(1).value() == "one");
        assert(cache.get(2).value() == "two");
    }

    // Test eviction order
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.put(3, 3);
        // Access 1 to make it recently used
        cache.get(1);
        // Add 4, should evict 2 (least recently used)
        cache.put(4, 4);
        assert(cache.get(2) == std::nullopt);
        assert(cache.get(1).value() == 1);
        assert(cache.get(3).value() == 3);
        assert(cache.get(4).value() == 4);
    }

    // Test update of existing key (refreshes recency)
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.put(3, 3);
        cache.put(1, 100); // Update existing, 1 becomes most recent
        cache.put(4, 4);   // Should evict 2 (now least recently used)
        assert(cache.get(2) == std::nullopt);
        assert(cache.get(1).value() == 100);
        assert(cache.get(3).value() == 3);
        assert(cache.get(4).value() == 4);
    }

    // Test erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2) == true);
        assert(cache.get(2) == std::nullopt);
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
        assert(cache.erase(99) == false); // non-existent key
        assert(cache.size() == 2);
    }

    // Test capacity = 1
    {
        LRUCache<int, int> cache(1);
        cache.put(1, 1);
        cache.put(2, 2); // evicts 1
        assert(cache.get(1) == std::nullopt);
        assert(cache.get(2).value() == 2);
    }

    // Test concurrent access from 4 threads
    {
        LRUCache<int, int> cache(100);
        constexpr int numThreads = 4;
        constexpr int opsPerThread = 500;
        std::vector<std::thread> threads;
        threads.reserve(numThreads);

        for (int t = 0; t < numThreads; ++t) {
            threads.emplace_back([&cache, t]() {
                for (int i = 0; i < opsPerThread; ++i) {
                    int key = (t * opsPerThread + i) % 200;
                    cache.put(key, key * 10);
                    cache.get(key);
                    if (i % 3 == 0) cache.erase(key + 1);
                }
            });
        }
        for (auto& th : threads) th.join();

        // Cache should be in a valid state
        assert(cache.size() <= 100);
    }

    std::cout << "All tests passed.\n";
    return 0;
}
