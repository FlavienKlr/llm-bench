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
    explicit LRUCache(std::size_t capacity) : cap_(capacity) {}

    std::optional<V> get(const K& key) {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Need upgrade to unique lock for list reorder
        lock.unlock();
        std::unique_lock<std::shared_mutex> ulock(mutex_);
        // Re-check in case another thread removed it
        it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        order_.erase(it->second.orderIt);
        order_.push_front({key, it->second.value});
        it->second.orderIt = std::begin(order_);
        return it->second.value;
    }

    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            order_.erase(it->second.orderIt);
            map_.erase(it);
        }
        if (map_.size() >= cap_ && !map_.empty()) {
            auto& back = order_.back();
            map_.erase(back.first);
            order_.pop_back();
        }
        if (map_.size() >= cap_) return;
        order_.push_front({key, value});
        map_[key] = {value, std::begin(order_)};
    }

    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second.orderIt);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return map_.size();
    }

    // Returns keys from most-recently-used to least-recently-used
    std::vector<K> keysMRUtoLRU() const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        std::vector<K> result;
        result.reserve(order_.size());
        for (auto& [k, v] : order_) result.push_back(k);
        return result;
    }

private:
    struct Entry {
        V value;
        typename std::list<std::pair<K, V>>::iterator orderIt;
    };
    std::size_t cap_;
    mutable std::shared_mutex mutex_;
    std::unordered_map<K, Entry> map_;
    std::list<std::pair<K, V>> order_; // front = MRU
};

int main() {
    // Test 1: basic get/put
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(3, 300);
        assert(cache.get(1).value() == 100);
        assert(cache.get(2).value() == 200);
        assert(cache.get(3).value() == 300);
        assert(!cache.get(4).has_value());
    }

    // Test 2: eviction order (LRU evicted)
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        // Access key 1 to make it MRU
        cache.get(1);
        // Insert 4, should evict LRU (key 2)
        cache.put(4, 40);
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
        assert(cache.get(4).value() == 40);
    }

    // Test 3: update existing key promotes it
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        cache.put(1, 999); // update key 1
        cache.put(4, 40);  // should evict key 2 (now LRU)
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 999);
        assert(cache.get(3).value() == 30);
        assert(cache.get(4).value() == 40);
    }

    // Test 4: erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2));
        assert(!cache.get(2).has_value());
        assert(!cache.erase(2)); // double erase
        assert(cache.size() == 2);
        cache.put(4, 40);
        assert(cache.size() == 3);
    }

    // Test 5: eviction when capacity 1
    {
        LRUCache<int, std::string> cache(1);
        cache.put(1, "one");
        assert(cache.get(1).value() == "one");
        cache.put(2, "two");
        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == "two");
    }

    // Test 6: MRU-to-LRU ordering
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.put(3, 3);
        cache.get(1); // order: 1,3,2
        auto keys = cache.keysMRUtoLRU();
        assert(keys[0] == 1 && keys[1] == 3 && keys[2] == 2);
    }

    // Test 7: concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        // Pre-populate
        for (int i = 0; i < 50; ++i) cache.put(i, i * 10);

        constexpr int numThreads = 4;
        constexpr int numOps = 5000;
        std::thread threads[numThreads];

        for (int t = 0; t < numThreads; ++t) {
            threads[t] = std::thread([&cache, t]() {
                for (int i = 0; i < numOps; ++i) {
                    int key = (t * numOps + i) % 100;
                    if (i % 3 == 0) {
                        cache.put(key, key * 10);
                    } else if (i % 3 == 1) {
                        cache.get(key);
                    } else {
                        cache.erase(key);
                    }
                }
            });
        }
        for (auto& th : threads) th.join();
        // If we reach here without crashes/deadlocks, concurrency works
        assert(cache.size() <= 50);
    }

    return 0;
}
