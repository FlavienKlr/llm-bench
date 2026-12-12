#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <cassert>
#include <thread>
#include <string>
#include <iostream>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    // Get value; moves key to most-recently-used. Returns nullopt if missing.
    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second.second);
        it->second.second = order_.begin();
        return it->second.first;
    }

    // Put key-value; evicts LRU if over capacity. Updates existing keys.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second.first = value;
            order_.splice(order_.begin(), order_, it->second.second);
            it->second.second = order_.begin();
            return;
        }
        if (order_.size() >= capacity_) {
            auto last = std::prev(order_.end());
            map_.erase(last->first);
            order_.pop_back();
        }
        order_.push_front(key);
        map_[key] = {value, order_.begin()};
    }

    // Erase a key. Returns true if key existed.
    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second.second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mu_);
        return map_.size();
    }

    std::size_t capacity() const { return capacity_; }

private:
    std::size_t capacity_;
    mutable std::mutex mu_;
    std::list<K> order_; // front = MRU, back = LRU
    std::unordered_map<K, std::pair<V, typename std::list<K>::iterator>> map_;
};

int main() {
    // --- Basic put/get ---
    {
        LRUCache<int, std::string> cache(3);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(3, "three");
        assert(cache.get(1).value() == "one");
        assert(cache.get(2).value() == "two");
        assert(cache.get(3).value() == "three");
        assert(cache.size() == 3);
    }

    // --- Eviction order ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        // Access 1 to make it MRU; 2 becomes LRU
        cache.get(1);
        cache.put(4, 40); // evicts key 2
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
        assert(cache.get(4).value() == 40);
        assert(cache.size() == 3);
    }

    // --- Update existing key (no eviction, just value change + reorder) ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        cache.put(1, 99); // update key 1
        assert(cache.get(1).value() == 99);
        assert(cache.size() == 3);
        // key 2 is now LRU; add 4 to evict 2
        cache.put(4, 40);
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 99);
    }

    // --- Erase ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.put(3, 3);
        assert(cache.erase(2) == true);
        assert(!cache.get(2).has_value());
        assert(cache.size() == 2);
        assert(cache.erase(99) == false);
        // After erasing 2, adding 4 and 5: LRU is 1 first
        cache.put(4, 4);
        cache.put(5, 5); // evicts 1 (LRU after 3 was accessed more recently)
        assert(!cache.get(1).has_value());
        assert(cache.get(3).value() == 3);
    }

    // --- Eviction with capacity 1 ---
    {
        LRUCache<std::string, int> cache(1);
        cache.put("a", 1);
        assert(cache.get("a").value() == 1);
        cache.put("b", 2); // evicts "a"
        assert(!cache.get("a").has_value());
        assert(cache.get("b").value() == 2);
    }

    // --- Concurrent access from 4 threads ---
    {
        LRUCache<int, int> cache(50);
        // Pre-populate
        for (int i = 0; i < 50; ++i) cache.put(i, i * 10);

        std::thread threads[4];
        for (int t = 0; t < 4; ++t) {
            threads[t] = std::thread([&cache, t]() {
                for (int i = 0; i < 1000; ++i) {
                    int key = (t * 1000 + i) % 200;
                    cache.put(key, key + t);
                    cache.get(key);
                    if (i % 5 == 0) cache.erase(key);
                }
            });
        }
        for (auto& th : threads) th.join();
        // If we reach here without crashing/deadlock, concurrency test passes
        assert(cache.size() <= 50);
    }

    std::cout << "All tests passed.\n";
    return 0;
}
