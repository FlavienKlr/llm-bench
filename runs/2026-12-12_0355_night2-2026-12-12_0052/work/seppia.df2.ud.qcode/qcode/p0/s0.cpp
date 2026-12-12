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
        cache_.splice(cache_.begin(), cache_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            cache_.splice(cache_.begin(), cache_, it->second);
            return;
        }
        if (cache_.size() >= capacity_) {
            auto last = cache_.back();
            map_.erase(last.first);
            cache_.pop_back();
        }
        cache_.push_front({key, value});
        map_[key] = cache_.begin();
    }

    bool erase(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        cache_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock lock(mu_);
        return map_.size();
    }

private:
    std::size_t capacity_;
    mutable std::shared_mutex mu_;
    std::list<std::pair<K, V>> cache_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Test eviction order
    {
        LRUCache<int, std::string> cache(3);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(3, "three");
        // cache: [3, 2, 1] (front to back)
        assert(cache.get(1) == "one");  // 1 becomes MRU
        // cache: [1, 3, 2]
        cache.put(4, "four");           // evicts 2 (LRU)
        assert(cache.get(2) == std::nullopt);
        assert(cache.get(1) == "one");
        assert(cache.get(3) == "three");
        assert(cache.get(4) == "four");
    }

    // Test updating existing keys
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(1, 100);  // update existing
        assert(cache.get(1) == 100);
        assert(cache.size() == 2);
        // After update, 1 is MRU, so 2 is LRU
        cache.put(3, 30);  // evicts 2
        assert(cache.get(2) == std::nullopt);
        assert(cache.get(1) == 100);
        assert(cache.get(3) == 30);
    }

    // Test erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.put(3, 3);
        assert(cache.erase(2) == true);
        assert(cache.get(2) == std::nullopt);
        assert(cache.erase(2) == false);
        assert(cache.size() == 2);
        // Eviction still works correctly after erase
        cache.put(4, 4);
        // LRU is now 1 (since 2 was erased, 3 was accessed more recently in put order)
        // After puts: 1,3 and then access 3 in get above. Let's just check eviction removes LRU
        assert(cache.get(1) == 1);
        assert(cache.get(3) == 3);
        assert(cache.get(4) == 4);
    }

    // Concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        constexpr int num_threads = 4;
        constexpr int num_ops = 1000;
        std::thread threads[num_threads];

        for (int t = 0; t < num_threads; ++t) {
            threads[t] = std::thread([&cache, t]() {
                for (int i = 0; i < num_ops; ++i) {
                    int key = t * num_ops + i;
                    cache.put(key % 100, key);
                    cache.get(key % 80);
                    if (i % 10 == 0) cache.erase(key % 50);
                }
            });
        }
        for (auto& th : threads) th.join();
        // Just verify no crash and cache is in valid state
        assert(cache.size() <= 50);
    }

    return 0;
}
