#include <cassert>
#include <list>
#include <mutex>
#include <shared_mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>
#include <iostream>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {
        if (capacity == 0) throw std::invalid_argument("Capacity must be positive");
    }

    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Key exists: update value and move to front (most recently used)
            list_.erase(it->second.listIt);
            list_.push_front({key, value});
            it->second.listIt = list_.begin();
        } else {
            // Key is new: evict if at capacity
            if (list_.size() >= capacity_) {
                auto& back = list_.back();
                map_.erase(back.key);
                list_.pop_back();
            }
            list_.push_front({key, value});
            map_[key] = list_.begin();
        }
    }

    std::optional<V> get(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        list_.splice(list_.begin(), list_, it->second.listIt);
        return it->second.value;
    }

    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second.listIt);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return list_.size();
    }

    std::size_t capacity() const { return capacity_; }

private:
    struct Entry {
        K key;
        V value;
    };

    struct MapValue {
        std::list<Entry>::iterator listIt;
        V value;
    };

    std::size_t capacity_;
    mutable std::shared_mutex mutex_;
    std::list<Entry> list_;  // front = most recently used
    std::unordered_map<K, MapValue> map_;
};

// ─── Unit Tests ───────────────────────────────────────────────────────────────

void testEvictionOrder() {
    LRUCache<int, std::string> cache(3);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");
    // Evict 1 (least recently used)
    cache.put(4, "four");
    assert(!cache.get(1).has_value());
    assert(cache.get(2).has_value());
    assert(cache.get(3).has_value());
    assert(cache.get(4).has_value());
    assert(cache.size() == 3);
    std::cout << "  testEvictionOrder PASSED\n";
}

void testEvictionWithGetRefresh() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    // Access 1 to make it recently used, then insert 4 (evicts 2)
    assert(cache.get(1).value() == 10);
    cache.put(4, 40);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
    std::cout << "  testEvictionWithGetRefresh PASSED\n";
}

void testUpdateExistingKey() {
    LRUCache<std::string, int> cache(2);
    cache.put("a", 1);
    cache.put("b", 2);
    cache.put("a", 100);  // update existing, "a" becomes most recent
    cache.put("c", 3);    // evicts "b" (least recently used)
    assert(cache.get("a").value() == 100);
    assert(!cache.get("b").has_value());
    assert(cache.get("c").value() == 3);
    assert(cache.size() == 2);
    std::cout << "  testUpdateExistingKey PASSED\n";
}

void testErase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 1);
    cache.put(2, 2);
    cache.put(3, 3);
    assert(cache.erase(2) == true);
    assert(!cache.get(2).has_value());
    assert(cache.erase(2) == false);  // already erased
    assert(cache.size() == 2);
    // After erasing 2, inserting 4 should not evict anything (size 2 < cap 3)
    cache.put(4, 4);
    assert(cache.get(1).has_value());
    assert(cache.get(3).has_value());
    assert(cache.get(4).has_value());
    std::cout << "  testErase PASSED\n";
}

void testConcurrentAccess() {
    constexpr int kNumThreads = 4;
    constexpr int kOpsPerThread = 500;
    LRUCache<int, int> cache(50);

    std::vector<std::thread> threads;
    threads.reserve(kNumThreads);

    for (int t = 0; t < kNumThreads; ++t) {
        threads.emplace_back([&cache, t]() {
            for (int i = 0; i < kOpsPerThread; ++i) {
                int key = (t * kOpsPerThread + i) % 200;
                if (i % 3 == 0) {
                    cache.put(key, key * 10);
                } else if (i % 3 == 1) {
                    cache.get(key);
                } else {
                    cache.erase(key);
                }
            }
        });
    }

    for (auto& th : threads) th.join();

    // After concurrent ops, cache should still be valid
    assert(cache.size() <= 50);
    std::cout << "  testConcurrentAccess PASSED\n";
}

void testCapacityOne() {
    LRUCache<int, int> cache(1);
    cache.put(1, 1);
    assert(cache.get(1).value() == 1);
    cache.put(2, 2);  // evicts 1
    assert(!cache.get(1).has_value());
    assert(cache.get(2).value() == 2);
    std::cout << "  testCapacityOne PASSED\n";
}

int main() {
    std::cout << "Running LRU Cache tests...\n";
    testEvictionOrder();
    testEvictionWithGetRefresh();
    testUpdateExistingKey();
    testErase();
    testConcurrentAccess();
    testCapacityOne();
    std::cout << "All tests PASSED.\n";
    return 0;
}
