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
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        order_.splice(order_.begin(), order_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing key
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        // Evict if at capacity
        if (map_.size() >= capacity_) {
            auto last = order_.back();
            map_.erase(last.first);
            order_.pop_back();
        }
        // Insert new key at front
        order_.push_front({key, value});
        map_[key] = order_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mu_);
        return map_.size();
    }

    bool contains(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        return map_.find(key) != map_.end();
    }

private:
    std::size_t capacity_;
    std::list<std::pair<K, V>> order_; // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
    mutable std::mutex mu_;
};

int main() {
    // --- Basic get/put ---
    {
        LRUCache<int, std::string> cache(3);
        assert(!cache.get(1).has_value());
        cache.put(1, "one");
        cache.put(2, "two");
        assert(cache.get(1).value() == "one");
        assert(cache.get(2).value() == "two");
        assert(cache.size() == 2);
    }

    // --- Eviction order ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        // Access 1 to make it MRU: order becomes 1,3,2
        assert(cache.get(1).value() == 10);
        // Insert 4, evicts LRU which is 2
        cache.put(4, 40);
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
        assert(cache.get(4).value() == 40);
        assert(cache.size() == 3);
    }

    // --- Update existing key ---
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(1, 999); // update
        assert(cache.get(1).value() == 999);
        assert(cache.size() == 2);
        // 1 is now MRU, inserting 3 should evict 2
        cache.put(3, 300);
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 999);
    }

    // --- Erase ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2) == true);
        assert(!cache.get(2).has_value());
        assert(cache.erase(2) == false); // already erased
        assert(cache.size() == 2);
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
    }

    // --- Concurrent access from 4 threads ---
    {
        LRUCache<int, int> cache(100);
        constexpr int kNumThreads = 4;
        constexpr int kOpsPerThread = 10000;

        std::thread threads[kNumThreads];
        for (int t = 0; t < kNumThreads; ++t) {
            threads[t] = std::thread([&cache, t]() {
                for (int i = 0; i < kOpsPerThread; ++i) {
                    int key = t * kOpsPerThread + i;
                    cache.put(key, key * 2);
                    cache.get(key);
                    if (i % 10 == 0) {
                        cache.erase(key);
                    }
                }
            });
        }
        for (auto& th : threads) th.join();

        // Sanity: cache size should be <= capacity
        assert(cache.size() <= 100);
    }

    std::cout << "All tests passed.\n";
    return 0;
}
