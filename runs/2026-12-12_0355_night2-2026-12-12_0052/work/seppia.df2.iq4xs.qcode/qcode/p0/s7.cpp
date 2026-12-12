#include <list>
#include <unordered_map>
#include <optional>
#include <mutex>
#include <cassert>
#include <string>
#include <thread>
#include <vector>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : cap_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        list_.splice(list_.begin(), list_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing key, move to front
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        // Evict if at capacity
        if (list_.size() >= cap_) {
            auto& back = list_.back();
            map_.erase(back.first);
            list_.pop_back();
        }
        list_.push_front({key, value});
        map_[key] = list_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() {
        std::lock_guard<std::mutex> lock(mu_);
        return list_.size();
    }

    bool contains(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        return map_.find(key) != map_.end();
    }

private:
    std::size_t cap_;
    std::mutex mu_;
    std::list<std::pair<K, V>> list_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Test 1: Basic put and get
    {
        LRUCache<int, std::string> cache(2);
        cache.put(1, "one");
        cache.put(2, "two");
        assert(cache.get(1).value() == "one");
        assert(cache.get(2).value() == "two");
    }

    // Test 2: Eviction order
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        // Access key 1 to make it recently used
        cache.get(1);
        // Insert 4 — should evict key 2 (LRU)
        cache.put(4, 40);
        assert(!cache.contains(2));
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
        assert(cache.get(4).value() == 40);
    }

    // Test 3: Update existing key
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(1, 999); // update, moves key 1 to front
        assert(cache.get(1).value() == 999);
        // Now evict should remove key 2
        cache.put(3, 300);
        assert(!cache.contains(2));
        assert(cache.size() == 2);
    }

    // Test 4: Erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2));
        assert(!cache.contains(2));
        assert(cache.size() == 2);
        assert(!cache.erase(99)); // non-existent key
        // After erasing 2, inserting 4 should not evict anything extra
        cache.put(4, 40);
        assert(cache.contains(1));
        assert(cache.contains(3));
        assert(cache.contains(4));
    }

    // Test 5: Capacity 1 edge case
    {
        LRUCache<int, int> cache(1);
        cache.put(1, 10);
        cache.put(2, 20); // evicts key 1
        assert(!cache.contains(1));
        assert(cache.get(2).value() == 20);
    }

    // Test 6: Concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        // Pre-populate
        for (int i = 0; i < 50; ++i) {
            cache.put(i, i * 10);
        }

        std::vector<std::thread> threads;
        for (int t = 0; t < 4; ++t) {
            threads.emplace_back([&cache, t]() {
                for (int i = 0; i < 200; ++i) {
                    int key = (t * 200 + i) % 100;
                    cache.put(key, key + t);
                    cache.get(key);
                    if (i % 10 == 0) {
                        cache.erase(key);
                    }
                }
            });
        }
        for (auto& th : threads) th.join();

        // Just verify no crash and cache is in valid state
        assert(cache.size() <= 50);
    }

    // Test 7: Get non-existent key returns nullopt
    {
        LRUCache<int, int> cache(5);
        assert(!cache.get(42).has_value());
    }

    // Test 8: Eviction chain with interleaved gets and puts
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.put(3, 3);
        cache.get(1);         // order: 1, 3, 2
        cache.put(4, 4);     // evicts 2 -> order: 4, 1, 3
        cache.get(3);         // order: 3, 4, 1
        cache.put(5, 5);     // evicts 1 -> order: 5, 3, 4
        assert(!cache.contains(1));
        assert(!cache.contains(2));
        assert(cache.contains(3));
        assert(cache.contains(4));
        assert(cache.contains(5));
    }

    return 0;
}
