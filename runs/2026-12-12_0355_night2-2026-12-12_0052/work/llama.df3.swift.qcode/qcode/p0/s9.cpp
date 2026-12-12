#include <cassert>
#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <iostream>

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
            // Update existing key, move to front
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        // Evict if at capacity
        if (list_.size() >= capacity_) {
            auto last = list_.back();
            map_.erase(last.first);
            list_.pop_back();
        }
        list_.emplace_front(key, value);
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
        return list_.size();
    }

private:
    std::size_t capacity_;
    mutable std::mutex mtx_;
    std::list<std::pair<K, V>> list_; // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // --- Test eviction order ---
    {
        LRUCache<int, std::string> cache(3);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(3, "three");
        // Cache: [3, 2, 1] (MRU to LRU)
        // Access 1 to make it MRU: [1, 3, 2]
        assert(cache.get(1).value() == "one");
        // Now 2 is LRU; inserting 4 evicts 2
        cache.put(4, "four");
        assert(cache.get(2) == std::nullopt);
        assert(cache.get(1).value() == "one");
        assert(cache.get(3).value() == "three");
        assert(cache.get(4).value() == "four");
        std::cout << "Eviction order test passed.\n";
    }

    // --- Test update existing key ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(1, 999); // update
        assert(cache.get(1).value() == 999);
        assert(cache.size() == 2);
        cache.put(3, 300);
        cache.put(4, 400); // should evict 2 (LRU)
        assert(cache.get(2) == std::nullopt);
        assert(cache.get(1).value() == 999);
        std::cout << "Update existing key test passed.\n";
    }

    // --- Test erase ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2) == true);
        assert(cache.get(2) == std::nullopt);
        assert(cache.erase(2) == false); // already erased
        assert(cache.size() == 2);
        cache.put(4, 40);
        assert(cache.get(1).value() == 10); // 1 not evicted
        assert(cache.get(3).value() == 30);
        assert(cache.get(4).value() == 40);
        std::cout << "Erase test passed.\n";
    }

    // --- Test capacity-1 eviction ---
    {
        LRUCache<int, int> cache(1);
        cache.put(1, 10);
        cache.put(2, 20); // evicts 1
        assert(cache.get(1) == std::nullopt);
        assert(cache.get(2).value() == 20);
        std::cout << "Capacity-1 eviction test passed.\n";
    }

    // --- Concurrent access from 4 threads ---
    {
        LRUCache<int, int> cache(50);
        constexpr int numThreads = 4;
        constexpr int opsPerThread = 5000;
        std::atomic<int> sum{0};

        std::thread threads[numThreads];
        for (int t = 0; t < numThreads; ++t) {
            threads[t] = std::thread([&cache, t]() {
                for (int i = 0; i < opsPerThread; ++i) {
                    int key = (t * 100 + i) % 80;
                    cache.put(key, i);
                    auto val = cache.get(key);
                    if (val.has_value()) {
                        sum.fetch_add(val.value(), std::memory_order_relaxed);
                    }
                    if (i % 7 == 0) {
                        cache.erase(key);
                    }
                }
            });
        }
        for (auto& th : threads) th.join();
        // Just verify no crash and size is within bounds
        assert(cache.size() <= 50);
        std::cout << "Concurrent access test passed (sum=" << sum.load() << ").\n";
    }

    std::cout << "All tests passed.\n";
    return 0;
}
