#include <cassert>
#include <list>
#include <unordered_map>
#include <mutex>
#include <thread>
#include <optional>
#include <iostream>

template<typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        order_.splice(order_.begin(), order_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (order_.size() >= capacity_) {
            auto& last = order_.back();
            map_.erase(last.first);
            order_.pop_back();
        }
        order_.push_front({key, value});
        map_[key] = order_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mu_);
        return map_.size();
    }

private:
    std::size_t capacity_;
    std::mutex mu_;
    std::list<std::pair<K, V>> order_; // front = MRU
    std::unordered_map<K, typename std::list<std::pair<K,V>>::iterator> map_;
};

int main() {
    // --- Test eviction order ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(3, 300);
        // Evict 1 by accessing 2 then adding 4
        assert(cache.get(2).value() == 200);
        cache.put(4, 400); // evicts 1 (LRU)
        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == 200);
        assert(cache.get(3).value() == 300);
        assert(cache.get(4).value() == 400);
    }

    // --- Test update existing key ---
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(1, 99); // update
        assert(cache.get(1).value() == 99);
        assert(cache.size() == 2);
        cache.put(3, 30); // evicts 2 (LRU)
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 99);
    }

    // --- Test erase ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2));
        assert(!cache.get(2).has_value());
        assert(!cache.erase(2)); // erase again returns false
        assert(cache.size() == 2);
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
    }

    // --- Test eviction of updated key makes it MRU ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.put(3, 3);
        cache.put(1, 10); // updates 1 to MRU
        cache.put(4, 4);  // evicts 2 (LRU)
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 3);
        assert(cache.get(4).value() == 4);
    }

    // --- Concurrent access from 4 threads ---
    {
        LRUCache<int, int> cache(50);
        constexpr int numThreads = 4;
        constexpr int ops = 5000;
        std::vector<std::thread> threads;
        for (int t = 0; t < numThreads; ++t) {
            threads.emplace_back([&cache, t]() {
                for (int i = 0; i < ops; ++i) {
                    int key = (t * ops + i) % 100;
                    cache.put(key, key * 10 + t);
                    auto val = cache.get(key);
                    (void)val; // just exercise read path
                    if (i % 10 == 0) {
                        cache.erase(key);
                    }
                }
            });
        }
        for (auto& th : threads) th.join();
        // No crashes or data races; cache is in some valid state
        assert(cache.size() <= 50);
    }

    std::cout << "All tests passed.\n";
    return 0;
}
