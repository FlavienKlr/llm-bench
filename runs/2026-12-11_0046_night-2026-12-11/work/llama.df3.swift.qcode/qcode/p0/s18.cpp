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
        if (map_.size() >= capacity_) {
            map_.erase(order_.back().first);
            order_.pop_back();
        }
        order_.emplace_front(key, value);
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
    using ListEntry = std::pair<K, V>;
    using ListIt = typename std::list<ListEntry>::iterator;
    std::size_t capacity_;
    mutable std::shared_mutex mu_;
    std::list<ListEntry> order_;
    std::unordered_map<K, ListIt> map_;
};

int main() {
    // Test basic put and get
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 100);
        cache.put(2, 200);
        assert(cache.get(1).value() == 100);
        assert(cache.get(2).value() == 200);
        assert(!cache.get(3).has_value());
    }

    // Test eviction order
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.put(3, 3);
        // Access 1 to make it recently used
        cache.get(1);
        // Insert 4, should evict 2 (least recently used)
        cache.put(4, 4);
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 1);
        assert(cache.get(3).value() == 3);
        assert(cache.get(4).value() == 4);
    }

    // Test update of existing key
    {
        LRUCache<int, std::string> cache(2);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(1, "uno");
        assert(cache.get(1).value() == "uno");
        assert(cache.size() == 2);
        // 2 should still be there
        assert(cache.get(2).value() == "two");
    }

    // Test erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2));
        assert(!cache.get(2).has_value());
        assert(cache.size() == 2);
        assert(!cache.erase(99));
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
    }

    // Test capacity eviction chains
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.put(3, 3); // evicts 1
        assert(!cache.get(1).has_value());
        cache.put(4, 4); // evicts 2
        assert(!cache.get(2).has_value());
        assert(cache.size() == 2);
    }

    // Test concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        constexpr int numThreads = 4;
        constexpr int opsPerThread = 500;
        std::thread threads[numThreads];
        for (int t = 0; t < numThreads; ++t) {
            threads[t] = std::thread([&cache, t]() {
                for (int i = 0; i < opsPerThread; ++i) {
                    int key = t * opsPerThread + i;
                    cache.put(key, key * 2);
                    auto val = cache.get(key);
                    // value might be evicted by other threads, so just check no crash
                    (void)val;
                    cache.erase(key);
                }
            });
        }
        for (auto& th : threads) th.join();
        // Cache should still be in a consistent state
        assert(cache.size() <= 50);
    }

    return 0;
}
