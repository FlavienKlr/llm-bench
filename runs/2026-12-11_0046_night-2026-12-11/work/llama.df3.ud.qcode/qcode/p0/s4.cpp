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

    // Returns value if key exists (and promotes it), else nullopt.
    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        order_.splice(order_.begin(), order_, it->second.second);
        it->second.second = order_.begin();
        return it->second.first;
    }

    // Insert or update key. Evicts LRU item if over capacity.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing
            it->second.first = value;
            order_.splice(order_.begin(), order_, it->second.second);
            it->second.second = order_.begin();
            return;
        }
        if (map_.size() == capacity_) {
            // Evict least recently used (back of list)
            map_.erase(order_.back().first);
            order_.pop_back();
        }
        order_.push_front(key);
        map_[key] = {value, order_.begin()};
    }

    // Returns true if key was removed.
    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second.second);
        map_.erase(it);
        return true;
    }

    std::size_t size() {
        std::lock_guard<std::mutex> lock(mu_);
        return map_.size();
    }

private:
    std::size_t capacity_;
    std::mutex mu_;
    // Front = most recently used, Back = least recently used
    std::list<K> order_;
    std::unordered_map<K, std::pair<V, typename std::list<K>::iterator>> map_;
};

int main() {
    // --- Test eviction order ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.get(1).value() == 10); // 1 is now most recent
        cache.put(4, 40); // evicts 2 (LRU)
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
        assert(cache.get(4).value() == 40);
        std::cout << "Eviction order: PASSED\n";
    }

    // --- Test update of existing key ---
    {
        LRUCache<int, std::string> cache(2);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(1, "ONE"); // update, promotes 1
        assert(cache.get(1).value() == "ONE");
        cache.put(3, "three"); // evicts 2
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == "ONE");
        assert(cache.size() == 2);
        std::cout << "Update existing key: PASSED\n";
    }

    // --- Test erase ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(3, 300);
        assert(cache.erase(2) == true);
        assert(!cache.get(2).has_value());
        assert(cache.erase(2) == false);
        assert(cache.size() == 2);
        // After erase, LRU is 1
        cache.put(4, 400);
        assert(!cache.get(1).has_value()); // 1 was LRU, evicted
        assert(cache.get(3).value() == 300);
        assert(cache.get(4).value() == 400);
        std::cout << "Erase: PASSED\n";
    }

    // --- Concurrent access from 4 threads ---
    {
        LRUCache<int, int> cache(50);
        constexpr int numThreads = 4;
        constexpr int opsPerThread = 10000;
        std::thread threads[numThreads];

        for (int t = 0; t < numThreads; ++t) {
            threads[t] = std::thread([&cache, t]() {
                for (int i = 0; i < opsPerThread; ++i) {
                    int key = (t * opsPerThread + i) % 100;
                    cache.put(key, key * 10 + t);
                    cache.get(key);
                    if (i % 7 == 0) cache.erase(key + 1);
                }
            });
        }
        for (auto& th : threads) th.join();
        // Just verify no crash and cache is in valid state
        assert(cache.size() <= 50);
        std::cout << "Concurrent access (4 threads): PASSED\n";
    }

    std::cout << "All tests passed.\n";
    return 0;
}
