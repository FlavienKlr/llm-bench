#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // We need a mutable lock to update recency, so upgrade.
        lock.unlock();
        lock.reset();
        std::unique_lock<std::shared_mutex> wlock(mutex_);
        // Re-check after re-acquiring write lock (another thread might have erased).
        it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        order_..splice(order_.begin(), order_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing value and move to front
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (order_.size() >= capacity_) {
            // Evict least recently used (back)
            map_.erase(order_.back().first);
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
    std::list<std::pair<K, V>> order_; // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // --- Basic get/put ---
    {
        LRUCache<int, std::string> cache(3);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(3, "three");
        assert(cache.get(1).value() == "one");
        assert(cache.get(2).value() == "two");
        assert(cache.get(3).value() == "three");
        assert(!cache.get(4).has_value());
    }

    // --- Eviction order ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        // Access 1 to make it recently used: order is 2, 3, 1
        cache.get(1);
        // Insert 4, should evict 2 (LRU)
        cache.put(4, 40);
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
        assert(cache.get(4).value() == 40);
    }

    // --- Update existing key ---
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(1, 999); // update
        assert(cache.get(1).value() == 999);
        assert(cache.size() == 2);
        // 1 is now MRU, 2 is LRU
        cache.put(3, 300); // evict 2
        assert(!cache.get(2).has_value());
    }

    // --- Erase ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.put(3, 3);
        assert(cache.erase(2));
        assert(!cache.get(2).has_value());
        assert(!cache.erase(2)); // already erased
        assert(cache.size() == 2);
        assert(cache.get(1).value() == 1);
        assert(cache.get(3).value() == 3);
    }

    // --- Concurrent access from 4 threads ---
    {
        LRUCache<int, int> cache(50);
        constexpr int numThreads = 4;
        constexpr int numOps = 1000;

        std::vector<std::thread> threads;
        for (int t = 0; t < numThreads; ++t) {
            threads.emplace_back([&cache, t]() {
                for (int i = 0; i < numOps; ++i) {
                    int key = (t * numOps + i) % 200;
                    cache.put(key, key * 10);
                    auto val = cache.get(key);
                    if (val.has_value()) {
                        assert(val.value() == key * 10);
                    }
                    if (i % 10 == 0) {
                        cache.erase(key);
                    }
                }
            });
        }
        for (auto& th : threads) th.join();
        // Cache should still be consistent
        assert(cache.size() <= 50);
    }

    // --- Eviction at capacity=1 ---
    {
        LRUCache<int, int> cache(1);
        cache.put(1, 1);
        cache.put(2, 2);
        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == 2);
        cache.put(1, 1);
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 1);
    }

    // --- Size tracks correctly ---
    {
        LRUCache<int, int> cache(5);
        assert(cache.size() == 0);
        cache.put(1, 1);
        cache.put(2, 2);
        assert(cache.size() == 2);
        cache.erase(1);
        assert(cache.size() == 1);
        cache.put(3, 3);
        cache.put(4, 4);
        cache.put(5, 5);
        cache.put(6, 6); // evicts 2
        assert(cache.size() == 5);
    }

    // --- String keys ---
    {
        LRUCache<std::string, int> cache(2);
        cache.put("alpha", 1);
        cache.put("beta", 2);
        assert(cache.get("alpha").value() == 1);
        cache.put("gamma", 3); // evicts beta
        assert(!cache.get("beta").has_value());
        assert(cache.get("alpha").value() == 1);
        assert(cache.get("gamma").value() == 3);
    }

    // --- Repeated access prevents eviction ---
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 100);
        cache.put(2, 200);
        for (int i = 0; i < 5; ++i) cache.get(1); // keep 1 hot
        cache.put(3, 300); // evicts 2, not 1
        assert(cache.get(1).value() == 100);
        assert(!cache.get(2).has_value());
        assert(cache.get(3).value() == 300);
    }

    // --- Concurrent eviction stress ---
    {
        LRUCache<int, int> cache(10);
        std::atomic<int> hitCount{0};
        std::vector<std::thread> threads;
        for (int t = 0; t < 4; ++t) {
            threads.emplace_back([&]() {
                for (int i = 0; i < 2000; ++i) {
                    int key = i % 30;
                    cache.put(key, key);
                    if (cache.get(key).has_value()) hitCount++;
                }
            });
        }
        for (auto& th : threads) th.join();
        assert(cache.size() <= 10);
        assert(hitCount > 0);
    }

    return 0;
}
