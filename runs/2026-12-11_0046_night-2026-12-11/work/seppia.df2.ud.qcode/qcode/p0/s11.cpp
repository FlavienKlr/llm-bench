#include <list>
#include <vector>
#include <unordered_map>
#include <optional>
#include <shared_mutex>
#include <cassert>
#include <thread>
#include <string>
#include <algorithm>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    // Returns value if key exists, updates recency
    std::optional<V> get(const K& key) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        order_.splice(order_.begin(), order_, it->second);
        return it->second->second;
    }

    // Insert or update; evicts LRU if capacity exceeded
    void put(const K& key, const V& value) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (order_.size() >= capacity_) {
            auto& back = order_.back();
            map_.erase(back.first);
            order_.pop_back();
        }
        order_.push_front({key, value});
        map_[key] = order_.begin();
    }

    // Erase a key; returns true if key existed
    bool erase(const K& key) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock lock(mutex_);
        return map_.size();
    }

private:
    std::size_t capacity_;
    std::shared_mutex mutex_;
    std::list<std::pair<K, V>> order_; // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

// --------------- Unit Tests ---------------

void testEvictionOrder() {
    LRUCache<int, std::string> cache(3);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");
    // Access key 1 to make it recently used: order becomes 1,3,2
    assert(cache.get(1).value() == "one");
    // Insert 4, evicts key 2 (LRU)
    cache.put(4, "four");
    assert(cache.get(2) == std::nullopt);
    assert(cache.get(1).value() == "one");
    assert(cache.get(3).value() == "three");
    assert(cache.get(4).value() == "four");
}

void testUpdateExistingKey() {
    LRUCache<int, int> cache(2);
    cache.put(1, 10);
    cache.put(2, 20);
    // Update key 1, should refresh recency, not increase size
    cache.put(1, 100);
    assert(cache.get(1).value() == 100);
    assert(cache.size() == 2);
    // Key 2 is now LRU
    cache.put(3, 30); // evicts 2
    assert(cache.get(2) == std::nullopt);
    assert(cache.get(1).value() == 100);
}

void testErase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 1);
    cache.put(2, 2);
    cache.put(3, 3);
    assert(cache.erase(2) == true);
    assert(cache.size() == 2);
    assert(cache.get(2) == std::nullopt);
    assert(cache.erase(99) == false);
    // 1 and 3 still present
    assert(cache.get(1).value() == 1);
    assert(cache.get(3).value() == 3);
}

void testConcurrentAccess() {
    LRUCache<int, int> cache(50);
    constexpr int numThreads = 4;
    constexpr int opsPerThread = 5000;

    std::vector<std::thread> threads;
    for (int t = 0; t < numThreads; ++t) {
        threads.emplace_back([&cache, t]() {
            for (int i = 0; i < opsPerThread; ++i) {
                int key = (t * opsPerThread + i) % 100;
                cache.put(key, i);
                cache.get(key);
                if (i % 3 == 0) {
                    cache.erase((key + 1) % 100);
                }
            }
        });
    }
    for (auto& th : threads) th.join();

    // Just verifying no crashes/deadlocks; size <= capacity
    assert(cache.size() <= 50);
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrentAccess();
    return 0;
}
