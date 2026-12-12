#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <thread>
#include <unordered_map>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (map_.size() >= capacity_) {
            auto& back = order_.back();
            map_.erase(back.first);
            order_.pop_back();
        }
        order_.push_front({key, value});
        map_[key] = order_.begin();
    }

    bool erase(const K& key) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock lock(mutex_);
        return map_.size();
    }

private:
    std::size_t capacity_;
    mutable std::shared_mutex mutex_;
    std::list<std::pair<K, V>> order_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Basic put and get
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(3, 300);
        assert(cache.get(1).value() == 100);
        assert(cache.get(2).value() == 200);
        assert(cache.get(3).value() == 300);
    }

    // Eviction order: accessing 1 makes 2 the LRU
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        cache.get(1);            // 1 is now most recently used; order: 1,3,2
        cache.put(4, 40);        // evicts 2 (LRU)
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
        assert(cache.get(4).value() == 40);
    }

    // Update existing key (no eviction, refreshes position)
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(1, 99);        // update, no eviction
        assert(cache.size() == 2);
        assert(cache.get(1).value() == 99);
        cache.put(3, 30);        // evicts 2 (now LRU since 1 was updated)
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 99);
    }

    // Erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2));
        assert(!cache.get(2).has_value());
        assert(cache.size() == 2);
        assert(!cache.erase(99));
        cache.put(4, 40);        // evicts 1 (LRU)
        assert(!cache.get(1).has_value());
        assert(cache.get(3).value() == 30);
    }

    // Capacity = 1
    {
        LRUCache<int, std::string> cache(1);
        cache.put(1, "one");
        assert(cache.get(1).value() == "one");
        cache.put(2, "two");
        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == "two");
    }

    // Concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        // Pre-populate
        for (int i = 0; i < 50; ++i) cache.put(i, i * 10);

        constexpr int numThreads = 4;
        constexpr int opsPerThread = 5000;
        std::thread threads[numThreads];

        for (int t = 0; t < numThreads; ++t) {
            threads[t] = std::thread([&cache, t]() {
                for (int i = 0; i < opsPerThread; ++i) {
                    int key = (t * 13 + i) % 100;
                    cache.put(key, key * 10 + t);
                    cache.get(key);
                    if (i % 7 == 0) cache.erase(key);
                    cache.size(); // exercise shared lock
                }
            });
        }
        for (auto& th : threads) th.join();
        // No assertion on exact contents due to race interleaving,
        // but no crash/deadlock/UB means thread safety holds.
        assert(cache.size() <= 50);
    }

    return 0;
}
