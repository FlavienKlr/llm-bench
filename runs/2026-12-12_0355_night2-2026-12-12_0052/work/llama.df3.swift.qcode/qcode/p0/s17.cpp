#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <cassert>
#include <thread>
#include <string>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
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
            map_.erase(order_.back().first);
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

    // Helper for testing: peek at eviction order (front = most recent)
    std::vector<K> order() const {
        std::lock_guard<std::mutex> lock(mu_);
        std::vector<K> result;
        for (auto& p : order_) result.push_back(p.first);
        return result;
    }

private:
    std::size_t capacity_;
    std::list<std::pair<K, V>> order_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
    mutable std::mutex mu_;
};

int main() {
    // Test 1: basic put and get
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(3, 300);
        assert(cache.get(1).value() == 100);
        assert(cache.get(2).value() == 200);
        assert(cache.get(3).value() == 300);
    }

    // Test 2: eviction order — accessing a key protects it
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.put(3, 3);
        cache.get(1);           // 1 is now most recent
        cache.put(4, 4);        // evicts 2 (LRU)
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 1);
        assert(cache.get(3).value() == 3);
        assert(cache.get(4).value() == 4);
    }

    // Test 3: eviction when at capacity — no get, sequential inserts
    {
        LRUCache<int, std::string> cache(2);
        cache.put(10, "a");
        cache.put(20, "b");
        cache.put(30, "c");     // evicts 10
        assert(!cache.get(10).has_value());
        assert(cache.get(20).value() == "b");
        assert(cache.get(30).value() == "c");
    }

    // Test 4: update existing key refreshes position, no eviction
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(1, 99);       // update, not eviction
        assert(cache.size() == 2);
        assert(cache.get(1).value() == 99);
        cache.put(3, 30);       // evicts 2
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 99);
    }

    // Test 5: erase removes key
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 1);
        cache.put(2, 2);
        assert(cache.erase(1) == true);
        assert(!cache.get(1).has_value());
        assert(cache.erase(1) == false);
        assert(cache.size() == 1);
    }

    // Test 6: erase affects eviction order
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.erase(1);
        cache.put(3, 3);        // evicts 2 since 1 is already gone
        assert(!cache.get(2).has_value());
        assert(cache.get(3).value() == 3);
        assert(cache.size() == 2);
    }

    // Test 7: concurrent access from 4 threads
    {
        LRUCache<int, int> cache(100);
        constexpr int numThreads = 4;
        constexpr int opsPerThread = 5000;
        std::thread threads[numThreads];

        for (int t = 0; t < numThreads; ++t) {
            threads[t] = std::thread([&cache, t]() {
                for (int i = 0; i < opsPerThread; ++i) {
                    int key = (t * 1000 + i) % 200;
                    cache.put(key, i);
                    cache.get(key);
                    if (i % 3 == 0) cache.erase(key);
                }
            });
        }
        for (auto& th : threads) th.join();
        // If no deadlock/crash/UB, concurrency test passes
        assert(cache.size() <= 100);
    }

    return 0;
}
