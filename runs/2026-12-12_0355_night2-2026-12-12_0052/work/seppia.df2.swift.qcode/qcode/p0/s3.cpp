#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <string>
#include <thread>
#include <unordered_map>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : cap_(capacity) {}

    std::optional<V> get(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (map_.size() >= cap_) {
            map_.erase(order_.back().first);
            order_.pop_back();
        }
        order_.push_front({key, value});
        map_[key] = order_.begin();
    }

    bool erase(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock lock(mu_);
        return map_.size();
    }

private:
    std::size_t cap_;
    mutable std::shared_mutex mu_;
    std::list<std::pair<K, V>> order_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Test eviction order
    {
        LRUCache<int, std::string> cache(3);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(3, "three");
        // Cache: [3, 2, 1] (most recent first)
        // Access 1 to make it most recent
        assert(cache.get(1).value() == "one");
        // Cache: [1, 3, 2]
        // Insert 4, should evict 2 (LRU)
        cache.put(4, "four");
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == "one");
        assert(cache.get(3).value() == "three");
        assert(cache.get(4).value() == "four");
    }

    // Test updates of existing keys
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(1, 100); // update existing
        assert(cache.size() == 2);
        assert(cache.get(1).value() == 100);
        // After update, 1 is MRU, so 2 should be evicted next
        cache.put(3, 30);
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
        assert(cache.erase(2));
        assert(!cache.get(2).has_value());
        assert(!cache.erase(2)); // already erased
        assert(cache.size() == 2);
        cache.put(4, 4);
        // Cache has [4, 3, 1] — no eviction since size was 2 < 3
        assert(cache.size() == 3);
        assert(cache.get(1).has_value());
    }

    // Test capacity=1 edge case
    {
        LRUCache<int, int> cache(1);
        cache.put(1, 1);
        cache.put(2, 2);
        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == 2);
        assert(cache.size() == 1);
    }

    // Concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        constexpr int numThreads = 4;
        constexpr int numOps = 1000;
        std::thread threads[numThreads];
        for (int t = 0; t < numThreads; ++t) {
            threads[t] = std::thread([&cache, t]() {
                for (int i = 0; i < numOps; ++i) {
                    int key = t * 1000 + i;
                    cache.put(key, key * 2);
                    cache.get(key);
                    if (i % 3 == 0) cache.erase(key);
                }
            });
        }
        for (auto& th : threads) th.join();
        // Just verify it didn't crash and cache is valid
        assert(cache.size() <= 50);
    }

    return 0;
}
