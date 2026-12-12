#include <list>
#include <vector>
#include <unordered_map>
#include <optional>
#include <shared_mutex>
#include <cassert>
#include <thread>
#include <string>
#include <iostream>

template<typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : cap_(capacity) {}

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
            // Update existing
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (order_.size() >= cap_) {
            // Evict least recently used (back of list)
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
    using Entry = std::pair<K, V>;
    std::size_t cap_;
    mutable std::shared_mutex mu_;
    std::list<Entry> order_; // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<Entry>::iterator> map_;
};

int main() {
    // --- Test basic get/put ---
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

    // --- Test eviction order ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        // Access 1 to make it MRU, then add 4 (evicts 2, the LRU)
        cache.get(1);
        cache.put(4, 40);
        assert(!cache.get(2).has_value()); // evicted
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
        assert(cache.get(4).value() == 40);
    }

    // --- Test eviction of multiple entries ---
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.put(3, 3); // evicts 1
        assert(!cache.get(1).has_value());
        cache.get(2);
        cache.put(4, 4); // evicts 3
        assert(!cache.get(3).has_value());
        assert(cache.get(2).value() == 2);
        assert(cache.get(4).value() == 4);
    }

    // --- Test update of existing key ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(1, 100); // update, should move 1 to MRU
        assert(cache.get(1).value() == 100);
        assert(cache.size() == 2);
        cache.put(3, 30);
        cache.put(4, 40); // evicts 2 (LRU now)
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 100);
    }

    // --- Test erase ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2) == true);
        assert(!cache.get(2).has_value());
        assert(cache.erase(99) == false);
        assert(cache.size() == 2);
        // After erase, remaining order still works for eviction
        cache.put(4, 40); // evicts 1 (LRU)
        assert(!cache.get(1).has_value());
        assert(cache.get(3).value() == 30);
        assert(cache.get(4).value() == 40);
    }

    // --- Concurrent access from 4 threads ---
    {
        LRUCache<int, int> cache(50);
        // Pre-populate
        for (int i = 0; i < 50; ++i) cache.put(i, i * 10);

        std::vector<std::thread> threads;
        for (int t = 0; t < 4; ++t) {
            threads.emplace_back([&cache, t]() {
                for (int i = 0; i < 200; ++i) {
                    int key = (t * 200 + i) % 100;
                    if (i % 3 == 0) {
                        cache.put(key, i);
                    } else if (i % 3 == 1) {
                        cache.get(key);
                    } else {
                        cache.erase(key);
                    }
                }
            });
        }
        for (auto& th : threads) th.join();
        // Just verify it doesn't crash and size is within bounds
        assert(cache.size() <= 50);
    }

    std::cout << "All tests passed.\n";
    return 0;
}
