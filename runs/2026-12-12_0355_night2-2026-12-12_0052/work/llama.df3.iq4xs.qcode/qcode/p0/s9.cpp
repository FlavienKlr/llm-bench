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
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        order_.splice(order_.begin(), order_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing key, move to front
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        // Evict if at capacity
        if (order_.size() >= capacity_) {
            auto& back = order_.back();
            map_.erase(back.first);
            order_.pop_back();
        }
        // Insert new entry at front
        order_.push_front({key, value});
        map_[key] = order_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.size();
    }

private:
    std::size_t capacity_;
    std::mutex mutable mutex_;
    std::list<std::pair<K, V>> order_; // front = most recent
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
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
    }

    // Test 2: Eviction order (LRU evicts least recently used)
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        // Access key 1 to make it most recently used
        assert(cache.get(1).value() == 10);
        // Insert 3, should evict key 2 (least recently used)
        cache.put(3, 30);
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
    }

    // Test 3: Update existing key refreshes usage
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 100);
        cache.put(2, 200);
        // Update key 1 — makes it most recently used
        cache.put(1, 999);
        // Insert 3, should evict key 2
        cache.put(3, 300);
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 999);
        assert(cache.get(3).value() == 300);
    }

    // Test 4: Erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.size() == 3);
        assert(cache.erase(2) == true);
        assert(cache.size() == 2);
        assert(!cache.get(2).has_value());
        assert(cache.erase(99) == false); // non-existent key
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
    }

    // Test 5: Capacity 1 edge case
    {
        LRUCache<int, int> cache(1);
        cache.put(1, 1);
        cache.put(2, 2); // evicts key 1
        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == 2);
    }

    // Test 6: Concurrent access from 4 threads
    {
        LRUCache<int, int> cache(10);
        constexpr int NUM_THREADS = 4;
        constexpr int OPS_PER_THREAD = 1000;

        std::thread threads[NUM_THREADS];
        for (int t = 0; t < NUM_THREADS; ++t) {
            threads[t] = std::thread([&cache, t]() {
                for (int i = 0; i < OPS_PER_THREAD; ++i) {
                    int key = (t * OPS_PER_THREAD + i) % 50;
                    cache.put(key, key * 10 + t);
                    cache.get(key);
                    if (i % 7 == 0) {
                        cache.erase((key + 1) % 50);
                    }
                }
            });
        }
        for (auto& th : threads) th.join();

        // Cache should still be valid (size within capacity)
        assert(cache.size() <= 10);
    }

    // Test 7: Eviction after erase frees space properly
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.erase(1);
        cache.put(3, 3); // should not evict anything since size < capacity
        cache.put(4, 4); // evicts 2
        assert(cache.get(3).value() == 3);
        assert(!cache.get(2).has_value());
        assert(cache.get(4).value() == 4);
    }

    return 0;
}
