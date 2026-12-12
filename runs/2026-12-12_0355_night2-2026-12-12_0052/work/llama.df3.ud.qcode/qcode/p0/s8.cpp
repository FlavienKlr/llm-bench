#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <thread>
#include <unordered_map>
#include <iostream>
#include <string>

template<typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        order_.splice(order_.begin(), order_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing value, move to front
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (order_.size() >= capacity_) {
            // Evict least recently used (back of list)
            auto last = std::prev(order_.end());
            map_.erase(last->first);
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

    bool contains(const K& key) {
        std::unique_lock lock(mu_); // need to update recency? No, just check.
        // Actually for contains we don't update recency
        std::shared_lock slock(mu_);
        return map_.find(key) != map_.end();
    }

private:
    std::size_t capacity_;
    mutable std::shared_mutex mu_;
    std::list<std::pair<K, V>> order_; // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Test 1: Basic put and get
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

    // Test 2: Eviction order (LRU eviction)
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        // Access 1 to make it MRU, so 2 is now LRU
        cache.get(1);
        // Insert 4, should evict 2 (LRU)
        cache.put(4, 40);
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
        assert(cache.get(4).value() == 40);
    }

    // Test 3: Update existing key doesn't grow size
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(1, 999); // update
        assert(cache.size() == 2);
        assert(cache.get(1).value() == 999);
        assert(cache.get(2).value() == 200);
    }

    // Test 4: Update existing key refreshes recency
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.put(1, 10); // update makes 1 MRU
        cache.put(3, 3); // should evict 2 (LRU)
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 3);
    }

    // Test 5: Erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2));
        assert(!cache.get(2).has_value());
        assert(!cache.erase(99)); // non-existent
        assert(cache.size() == 2);
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
    }

    // Test 6: Eviction cascade
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.put(3, 3); // evicts 1
        cache.put(4, 4); // evicts 2
        assert(!cache.get(1).has_value());
        assert(!cache.get(2).has_value());
        assert(cache.get(3).value() == 3);
        assert(cache.get(4).value() == 4);
    }

    // Test 7: Concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        constexpr int numThreads = 4;
        constexpr int numOps = 1000;

        // Pre-populate
        for (int i = 0; i < 50; ++i) {
            cache.put(i, i * 10);
        }

        std::vector<std::thread> threads;
        for (int t = 0; t < numThreads; ++t) {
            threads.emplace_back([&cache, t]() {
                for (int i = 0; i < numOps; ++i) {
                    int key = (t * numOps + i) % 200;
                    switch (i % 4) {
                        case 0: cache.put(key, i); break;
                        case 1: cache.get(key); break;
                        case 2: cache.erase(key); break;
                        case 3: cache.size(); break;
                    }
                }
            });
        }
        for (auto& t : threads) t.join();

        // Sanity: size should be within capacity
        assert(cache.size() <= 50);
    }

    std::cout << "All tests passed.\n";
    return 0;
}
