#include <cassert>
#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>
#include <algorithm>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        items_.splice(items_.begin(), items_, it->second.spine_iter);
        return it->second.value;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing
            it->second.value = value;
            items_.splice(items_.begin(), items_, it->second.spine_iter);
            return;
        }
        if (items_.size() >= capacity_) {
            // Evict least recently used (back of list)
            auto& back = items_.back();
            map_.erase(back.key);
            items_.pop_back();
        }
        items_.push_front({key, value});
        map_[key] = {std::next(items_.begin()), value};
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second.spine_iter);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.size();
    }

    std::size_t capacity() const { return capacity_; }

private:
    struct Entry {
        K key;
        V value;
    };

    std::size_t capacity_;
    std::list<Entry> items_; // front = MRU, back = LRU
    struct MapVal {
        std::list<Entry>::iterator spine_iter;
        V value;
    };
    std::unordered_map<K, MapVal> map_;
    mutable std::mutex mutex_;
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

    // Test 2: Eviction order — LRU evicted when capacity exceeded
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        // Access 1 to make it MRU; order is now 1(MRU), 3, 2(LRU)
        cache.get(1);
        cache.put(4, 40); // should evict key 2
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
        assert(cache.get(4).value() == 40);
    }

    // Test 3: Update existing key refreshes position
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 100);
        cache.put(2, 200);
        // Update key 1, making 2 the LRU
        cache.put(1, 999);
        cache.put(3, 300); // evicts 2
        assert(cache.get(1).value() == 999);
        assert(!cache.get(2).has_value());
        assert(cache.get(3).value() == 300);
    }

    // Test 4: Erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2) == true);
        assert(!cache.get(2).has_value());
        assert(cache.size() == 2);
        assert(cache.erase(2) == false); // already erased
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
    }

    // Test 5: Sequential eviction stress
    {
        LRUCache<int, int> cache(2);
        for (int i = 1; i <= 10; ++i) {
            cache.put(i, i * 100);
        }
        // Only keys 9 and 10 should remain
        assert(!cache.get(1).has_value());
        assert(!cache.get(8).has_value());
        assert(cache.get(9).value() == 900);
        assert(cache.get(10).value() == 1000);
        assert(cache.size() == 2);
    }

    // Test 6: Concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        constexpr int num_threads = 4;
        constexpr int ops_per_thread = 1000;

        std::vector<std::thread> threads;
        threads.reserve(num_threads);

        for (int t = 0; t < num_threads; ++t) {
            threads.emplace_back([&cache, t]() {
                for (int i = 0; i < ops_per_thread; ++i) {
                    int key = t * 10000 + i;
                    cache.put(key, key);
                    cache.get(key);
                    // Occasionally erase a key
                    if (i % 50 == 0) {
                        cache.erase(key);
                    }
                }
            });
        }

        for (auto& th : threads) th.join();

        // After concurrent ops, cache should not exceed capacity
        assert(cache.size() <= cache.capacity());

        // Verify consistency: put and immediately get in single-threaded
        LRUCache<int, int> cache2(10);
        for (int i = 0; i < 10; ++i) cache2.put(i, i);
        for (int i = 0; i < 10; ++i) assert(cache2.get(i).value() == i);
        assert(cache2.size() == 10);
    }

    return 0;
}
