#include <cassert>
#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <thread>
#include <iostream>
#include <string>

template<typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        list_.splice(list_.begin(), list_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing key
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        if (list_.size() >= capacity_) {
            // Evict least recently used (back of list)
            auto last = list_.back();
            map_.erase(last.first);
            list_.pop_back();
        }
        list_.push_front({key, value});
        map_[key] = list_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mtx_);
        return map_.size();
    }

    bool contains(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        return map_.find(key) != map_.end();
    }

private:
    using ListEntry = std::pair<K, V>;
    std::size_t capacity_;
    std::list<ListEntry> list_; // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<ListEntry>::iterator> map_;
    mutable std::mutex mtx_;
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
        assert(!cache.get(99).has_value());
    }

    // Test 2: Eviction order — accessing 1 makes it MRU, so 2 gets evicted
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        // Access 1, making 2 the LRU
        assert(cache.get(1).value() == 10);
        cache.put(4, 40); // Evicts 2
        assert(!cache.contains(2));
        assert(cache.contains(1));
        assert(cache.contains(3));
        assert(cache.contains(4));
    }

    // Test 3: Update existing key refreshes position
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.put(3, 3);
        cache.put(1, 100); // Update 1, now 2 is LRU
        assert(cache.get(1).value() == 100);
        cache.put(4, 4); // Evicts 2
        assert(!cache.contains(2));
        assert(cache.get(1).value() == 100);
    }

    // Test 4: Erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        assert(cache.erase(1));
        assert(!cache.contains(1));
        assert(!cache.erase(1)); // Already erased
        assert(cache.size() == 1);
        cache.put(3, 30);
        assert(cache.size() == 2);
    }

    // Test 5: Capacity eviction at size 1
    {
        LRUCache<int, int> cache(1);
        cache.put(1, 1);
        assert(cache.get(1).value() == 1);
        cache.put(2, 2);
        assert(!cache.contains(1));
        assert(cache.get(2).value() == 2);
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
                    if (i % 10 == 0) {
                        cache.erase(key);
                    }
                }
            });
        }
        for (auto& th : threads) th.join();
        // No crash or data race = pass
        std::cout << "Concurrent test passed.\n";
    }

    std::cout << "All tests passed.\n";
    return 0;
}
