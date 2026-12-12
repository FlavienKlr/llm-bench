#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <thread>
#include <unordered_map>
#include <iostream>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Upgrade to unique lock for list reorder
        lock.unlock();
        std::unique_lock<std::shared_mutex> ulock(mutex_);
        list_.splice(list_.begin(), list_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        if (list_.size() == capacity_) {
            auto last = list_.end();
            --last;
            map_.erase(last->first);
            list_.pop_back();
        }
        list_.push_front({key, value});
        map_[key] = list_.begin();
    }

    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return map_.size();
    }

    bool contains(const K& key) {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return map_.find(key) != map_.end();
    }

private:
    std::size_t capacity_;
    mutable std::shared_mutex mutex_;
    std::list<std::pair<K, V>> list_; // front = MRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // --- Eviction order ---
    {
        LRUCache<int, std::string> cache(3);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(3, "three");
        // Access 1 to make 2 the LRU
        assert(cache.get(1).value() == "one");
        // Insert 4 evicts 2
        cache.put(4, "four");
        assert(!cache.contains(2));
        assert(cache.get(1).has_value());
        assert(cache.get(3).has_value());
        assert(cache.get(4).has_value());
    }

    // --- Update existing key ---
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(1, 100); // update, makes 1 MRU
        assert(cache.get(1).value() == 100);
        assert(cache.size() == 2);
        // Now 2 is LRU
        cache.put(3, 30); // evicts 2
        assert(!cache.contains(2));
        assert(cache.get(1).value() == 100);
        assert(cache.get(3).value() == 30);
    }

    // --- Erase ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.put(3, 3);
        assert(cache.erase(2));
        assert(!cache.contains(2));
        assert(!cache.erase(2)); // double erase returns false
        assert(cache.size() == 2);
        assert(cache.get(1).value() == 1);
        assert(cache.get(3).value() == 3);
    }

    // --- Capacity 1 edge case ---
    {
        LRUCache<int, int> cache(1);
        cache.put(1, 100);
        assert(cache.get(1).value() == 100);
        cache.put(2, 200);
        assert(!cache.contains(1));
        assert(cache.get(2).value() == 200);
    }

    // --- Concurrent access from 4 threads ---
    {
        LRUCache<int, int> cache(100);
        constexpr int kNumThreads = 4;
        constexpr int kOpsPerThread = 10000;
        std::vector<std::thread> threads;
        threads.reserve(kNumThreads);

        for (int t = 0; t < kNumThreads; ++t) {
            threads.emplace_back([&cache, t]() {
                for (int i = 0; i < kOpsPerThread; ++i) {
                    int key = t * kOpsPerThread + i;
                    cache.put(key, key * 2);
                    cache.get(key);
                    if (i % 3 == 0) cache.erase(key);
                }
            });
        }
        for (auto& th : threads) th.join();

        // Basic sanity: cache should not have crashed
        std::cout << "All tests passed. Cache size after concurrency: "
                  << cache.size() << std::endl;
    }

    return 0;
}
