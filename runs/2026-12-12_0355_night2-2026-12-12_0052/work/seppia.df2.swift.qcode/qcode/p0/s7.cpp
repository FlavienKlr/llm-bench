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

    // Returns cached value or nullopt
    std::optional<V> get(const K& key) {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Need write lock to promote
        lock.unlock();
        lock.~shared_lock();
        std::unique_lock<std::shared_mutex> wlock(mutex_);
        // Re-find in case another thread erased it
        it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        order_.erase(it->second);
        order_.push_front({key, it->second->second});
        it->second = order_.begin();
        return it->second->second.second;
    }

    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            order_.erase(it->second);
            order_.push_front({key, value});
            it->second = order_.begin();
            return;
        }
        if (order_.size() == capacity_) {
            auto& last = order_.back();
            map_.erase(last.first);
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
    std::size_t capacity_;
    mutable std::shared_mutex mutex_;
    std::list<std::pair<K, V>> order_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // --- Test eviction order ---
    {
        LRUCache<int, std::string> cache(3);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(3, "three");
        // Access 1 to make 2 the LRU
        assert(cache.get(1).value() == "one");
        // Insert 4, evicts 2
        cache.put(4, "four");
        assert(cache.get(2) == std::nullopt);
        assert(cache.get(1).value() == "one");
        assert(cache.get(3).value() == "three");
        assert(cache.get(4).value() == "four");
        assert(cache.size() == 3);
    }

    // --- Test update existing key ---
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(1, 100); // update
        assert(cache.get(1).value() == 100);
        assert(cache.size() == 2);
        // 2 should now be LRU since 1 was updated
        cache.put(3, 30); // evicts 2
        assert(cache.get(2) == std::nullopt);
        assert(cache.get(1).value() == 100);
    }

    // --- Test erase ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.put(3, 3);
        assert(cache.erase(2));
        assert(!cache.erase(2));
        assert(cache.get(2) == std::nullopt);
        assert(cache.size() == 2);
        assert(cache.get(1).value() == 1);
        assert(cache.get(3).value() == 3);
    }

    // --- Concurrent access from 4 threads ---
    {
        LRUCache<int, int> cache(50);
        constexpr int numThreads = 4;
        constexpr int opsPerThread = 1000;
        std::thread threads[numThreads];
        for (int t = 0; t < numThreads; ++t) {
            threads[t] = std::thread([&cache, t]() {
                for (int i = 0; i < opsPerThread; ++i) {
                    int key = (t * opsPerThread + i) % 100;
                    if (i % 3 == 0) {
                        cache.put(key, key * 10 + t);
                    } else if (i % 3 == 1) {
                        cache.get(key);
                    } else {
                        cache.erase(key);
                    }
                }
            });
        }
        for (auto& th : threads) th.join();
        assert(cache.size() <= 50);
    }

    std::cout << "All tests passed.\n";
    return 0;
}
