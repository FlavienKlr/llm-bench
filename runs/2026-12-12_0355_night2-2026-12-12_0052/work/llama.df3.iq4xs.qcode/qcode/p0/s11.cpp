#include <cassert>
#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <thread>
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
        items_.splice(items_.begin(), items_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing key
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        // Evict if at capacity
        if (items_.size() >= capacity_) {
            auto& back = items_.back();
            map_.erase(back.first);
            items_.pop_back();
        }
        // Insert at front
        items_.emplace_front(key, value);
        map_[key] = items_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() {
        std::lock_guard<std::mutex> lock(mutex_);
        return items_.size();
    }

private:
    std::size_t capacity_;
    std::mutex mutex_;
    std::list<std::pair<K, V>> items_; // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Test basic put/get
    {
        LRUCache<int, std::string> cache(2);
        cache.put(1, "one");
        cache.put(2, "two");
        assert(cache.get(1).value() == "one");
        assert(cache.get(2).value() == "two");
        assert(!cache.get(3).has_value());
    }

    // Test eviction order (LRU evicted)
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.get(1);       // 1 becomes MRU, 2 is now LRU
        cache.put(3, 30);   // evicts 2 (LRU)
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
    }

    // Test update existing key (no eviction, refreshes position)
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(1, 100);  // update key 1, now 2 is LRU
        cache.put(3, 30);   // evicts 2
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 100);
        assert(cache.get(3).value() == 30);
    }

    // Test erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.put(3, 3);
        assert(cache.erase(2) == true);
        assert(!cache.get(2).has_value());
        assert(cache.erase(2) == false);
        assert(cache.size() == 2);
        cache.put(4, 4);
        assert(cache.size() == 3);
        assert(cache.get(1).value() == 1);
    }

    // Test capacity eviction with repeated accesses
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.put(3, 3);
        cache.get(1);
        cache.get(2);
        cache.get(3);  // 3 is MRU now, 1 is LRU
        cache.put(4, 4); // evicts 1
        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == 2);
    }

    // Concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        constexpr int numThreads = 4;
        constexpr int opsPerThread = 1000;
        std::atomic<int> successCount{0};

        std::thread threads[numThreads];
        for (int t = 0; t < numThreads; ++t) {
            threads[t] = std::thread([&cache, t]() {
                for (int i = 0; i < opsPerThread; ++i) {
                    int key = t * 1000 + i;
                    cache.put(key, key * 2);
                    auto val = cache.get(key);
                    if (val.has_value()) {
                        successCount++;
                    }
                    cache.erase(key);
                }
            });
        }
        for (int t = 0; t < numThreads; ++t) {
            threads[t].join();
        }
        assert(successCount == numThreads * opsPerThread);
    }

    std::cout << "All tests passed!\n";
    return 0;
}
