#include <cassert>
#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>
#include <iostream>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) {
            return std::nullopt;
        }
        // Move to front (most recently used)
        list_.splice(list_.begin(), list_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing key
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        // Evict if at capacity
        if (map_.size() >= capacity_) {
            auto& back = list_.back();
            map_.erase(back.first);
            list_.pop_back();
        }
        // Insert new entry at front
        list_.emplace_front(key, value);
        map_[key] = list_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) {
            return false;
        }
        list_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.size();
    }

    bool contains(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.find(key) != map_.end();
    }

private:
    std::size_t capacity_;
    std::mutex mutable mutex_;
    std::list<std::pair<K, V>> list_;  // front = MRU, back = LRU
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
        assert(!cache.get(4).has_value());
    }

    // Test 2: Eviction order (LRU evicted first)
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(3, 300);
        // Access key 1 to make it MRU, so order is: 1(MRU), 3, 2(LRU)
        cache.get(1);
        // Insert 4, should evict 2 (LRU)
        cache.put(4, 400);
        assert(!cache.contains(2));
        assert(cache.get(1).value() == 100);
        assert(cache.get(3).value() == 300);
        assert(cache.get(4).value() == 400);
    }

    // Test 3: Update existing key moves to front
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        // Update key 1 — now MRU is 1, then 3, then 2 (LRU)
        cache.put(1, 99);
        // Insert 4, should evict 2
        cache.put(4, 40);
        assert(!cache.contains(2));
        assert(cache.get(1).value() == 99);
        assert(cache.get(3).value() == 30);
    }

    // Test 4: Erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2) == true);
        assert(!cache.contains(2));
        assert(cache.erase(2) == false);  // already erased
        assert(cache.size() == 2);
        cache.put(4, 40);
        assert(cache.size() == 3);
        // Evict LRU which is now 1
        cache.put(5, 50);
        assert(!cache.contains(1));
    }

    // Test 5: Capacity of 1
    {
        LRUCache<int, int> cache(1);
        cache.put(1, 10);
        assert(cache.get(1).value() == 10);
        cache.put(2, 20);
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

        constexpr int num_threads = 4;
        constexpr int num_ops = 1000;
        std::vector<std::thread> threads;
        std::atomic<int> successes{0};

        for (int t = 0; t < num_threads; ++t) {
            threads.emplace_back([&cache, t]() {
                for (int i = 0; i < num_ops; ++i) {
                    int key = (t * num_ops + i) % 100;
                    // Mix of operations
                    switch ((t + i) % 3) {
                        case 0:
                            cache.put(key, key * 2);
                            break;
                        case 1:
                            cache.get(key);
                            break;
                        case 2:
                            cache.erase(key);
                            break;
                    }
                    successes++;
                }
            });
        }

        for (auto& t : threads) {
            t.join();
        }

        // Verify cache is in valid state (size <= capacity)
        assert(cache.size() <= 50);
        assert(successes == num_threads * num_ops);

        // Verify consistency: get all existing keys and check values make sense
        for (int i = 0; i < 100; ++i) {
            auto val = cache.get(i);
            if (val.has_value()) {
                // Value should be either i*10 (from pre-populate) or i*2 (from put)
                assert(val.value() == i * 10 || val.value() == i * 2);
            }
        }
    }

    std::cout << "All tests passed!" << std::endl;
    return 0;
}
