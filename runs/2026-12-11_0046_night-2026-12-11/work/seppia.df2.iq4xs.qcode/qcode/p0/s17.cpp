#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <cassert>
#include <thread>
#include <string>
#include <iostream>

template<typename K, typename V>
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
        // Insert at front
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
        return list_.size();
    }

private:
    std::size_t capacity_;
    std::mutex mutex_;
    std::list<std::pair<K, V>> list_;  // front = most recently used
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // --- Test basic get/put ---
    {
        LRUCache<int, std::string> cache(3);
        assert(!cache.get(1).has_value());
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(3, "three");
        assert(cache.get(1).value() == "one");
        assert(cache.get(2).value() == "two");
        assert(cache.get(3).value() == "three");
    }

    // --- Test eviction order ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(3, 300);
        // Access key 1 to make it recently used; order: 1, 3, 2
        assert(cache.get(1).value() == 100);
        // Insert 4 -> evicts LRU which is 2
        cache.put(4, 400);
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 100);
        assert(cache.get(3).value() == 300);
        assert(cache.get(4).value() == 400);
    }

    // --- Test update of existing key ---
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(1, 99);  // update
        assert(cache.get(1).value() == 99);
        assert(cache.size() == 2);
        // Now 1 is most recent, 2 is LRU
        cache.put(3, 30);  // evicts 2
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 99);
        assert(cache.get(3).value() == 30);
    }

    // --- Test erase ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2) == true);
        assert(!cache.get(2).has_value());
        assert(cache.erase(2) == false);  // already erased
        assert(cache.size() == 2);
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
    }

    // --- Test eviction with size 1 ---
    {
        LRUCache<int, int> cache(1);
        cache.put(1, 10);
        assert(cache.get(1).value() == 10);
        cache.put(2, 20);  // evicts 1
        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == 20);
    }

    // --- Concurrent access from 4 threads ---
    {
        LRUCache<int, int> cache(100);
        constexpr int numThreads = 4;
        constexpr int opsPerThread = 10000;

        std::thread workers[numThreads];
        for (int t = 0; t < numThreads; ++t) {
            workers[t] = std::thread([&cache, t]() {
                for (int i = 0; i < opsPerThread; ++i) {
                    int key = (t * opsPerThread + i) % 200;
                    cache.put(key, key * 10);
                    cache.get(key);
                    if (i % 5 == 0) {
                        cache.erase(key);
                    }
                }
            });
        }
        for (int t = 0; t < numThreads; ++t) {
            workers[t].join();
        }
        // Cache should still be valid, size <= 100
        assert(cache.size() <= 100);
    }

    std::cout << "All tests passed.\n";
    return 0;
}
