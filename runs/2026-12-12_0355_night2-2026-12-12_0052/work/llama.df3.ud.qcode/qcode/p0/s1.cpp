#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    // Returns pointer to value if key exists, promotes to most-recently-used.
    std::optional<V> get(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        usage_.splice(usage_.begin(), usage_, it->second.listIt);
        return it->second.value;
    }

    void put(const K& key, const V& value) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing
            it->second.value = value;
            usage_.splice(usage_.begin(), usage_, it->second.listIt);
            return;
        }
        // Evict if at capacity
        if (usage_.size() >= capacity_ && capacity_ > 0) {
            map_.erase(usage_.back().first);
            usage_.pop_back();
        }
        usage_.emplace_front(key, value);
        map_[key] {usage_.begin()->second, &*usage_.begin()};
        // Fix the list iterator stored in map_
        map_[key].listIt = usage_.begin();
    }

    bool erase(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        usage_.erase(it->second.listIt);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock lock(mu_);
        return map_.size();
    }

    std::size_t capacity() const { return capacity_; }

private:
    struct Entry {
        K first;
        V second;
    };

    struct MapValue {
        V value;
        typename std::list<Entry>::iterator listIt;
    };

    std::size_t capacity_;
    mutable std::shared_mutex mu_;
    std::list<Entry> usage_;  // front = most recently used
    std::unordered_map<K, MapValue> map_;
};

// --------------- Unit Tests ---------------

void testEvictionOrder() {
    LRUCache<int, std::string> cache(3);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");
    // Cache: [3, 2, 1] (MRU -> LRU)
    // Access 1 to make it MRU: [1, 3, 2]
    assert(cache.get(1).value() == "one");
    // Insert 4 evicts LRU which is 2
    cache.put(4, "four");
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == "one");
    assert(cache.get(3).value() == "three");
    assert(cache.get(4).value() == "four");
}

void testUpdateExistingKey() {
    LRUCache<int, int> cache(2);
    cache.put(1, 10);
    cache.put(2, 20);
    // Update key 1 — should NOT cause eviction
    cache.put(1, 100);
    assert(cache.size() == 2);
    assert(cache.get(1).value() == 100);
    // Update also promotes MRU position
    cache.put(3, 30);  // evicts 2 (LRU)
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 100);
    assert(cache.get(3).value() == 30);
}

void testErase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.erase(2));
    assert(!cache.get(2).has_value());
    assert(cache.size() == 2);
    assert(!cache.erase(99));
    // After erase, 1 is LRU
    cache.put(4, 40);  // should evict 1
    assert(!cache.get(1).has_value());
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
}

void testConcurrentAccess() {
    LRUCache<int, int> cache(50);
    // Pre-populate
    for (int i = 0; i < 50; ++i) cache.put(i, i * 10);

    std::thread threads[4];
    for (int t = 0; t < 4; ++t) {
        threads[t] = std::thread([&cache, t]() {
            for (int i = 0; i < 200; ++i) {
                int key = (t * 200 + i) % 80;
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
    // Just ensure no crash/deadlock and size within bounds
    assert(cache.size() <= 50);
}

void testCapacityOne() {
    LRUCache<std::string, int> cache(1);
    cache.put("a", 1);
    assert(cache.get("a").value() == 1);
    cache.put("b", 2);
    assert(!cache.get("a").has_value());
    assert(cache.get("b").value() == 2);
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrentAccess();
    testCapacityOne();
    return 0;
}
