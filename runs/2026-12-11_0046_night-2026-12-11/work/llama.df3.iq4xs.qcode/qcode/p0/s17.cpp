#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <sstream>
#include <stdexcept>
#include <thread>
#include <unordered_map>
#include <iostream>

template<typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {
        if (capacity_ == 0) throw std::invalid_argument("capacity must be > 0");
    }

    std::optional<V> get(const K& key) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        order_.splice(order_.begin(), order_, it->second.orderIt);
        return it->second.value;
    }

    void put(const K& key, const V& value) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing key
            it->second.value = value;
            order_.splice(order_.begin(), order_, it->second.orderIt);
            return;
        }
        // Evict if at capacity
        if (order_.size() >= capacity_) {
            auto& back = order_.back();
            map_.erase(back.key);
            order_.pop_back();
        }
        // Insert new entry at front
        order_.push_front({key, value, order_.begin()});
        map_[key] = {value, order_.begin()};
    }

    bool erase(const K& key) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second.orderIt);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock lock(mutex_);
        return map_.size();
    }

    std::size_t capacity() const { return capacity_; }

private:
    struct Entry {
        K key;
        V value;
        typename std::list<Entry>::iterator orderIt;
    };

    std::size_t capacity_;
    mutable std::shared_mutex mutex_;
    std::list<Entry> order_; // front = MRU, back = LRU
    std::unordered_map<K, Entry> map_;
};

void testBasicGetPut() {
    LRUCache<int, std::string> cache(3);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");
    assert(cache.get(1).value() == "one");
    assert(cache.get(2).value() == "two");
    assert(cache.get(3).value() == "three");
    assert(!cache.get(4).has_value());
    std::cout << "  testBasicGetPut PASSED\n";
}

void testEvictionOrder() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    // Access 1 to make it recently used: order is 2(LRU), 3, 1(MRU)
    cache.get(1);
    // Insert 4, evicts 2 (LRU)
    cache.put(4, 40);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
    assert(cache.size() == 3);
    std::cout << "  testEvictionOrder PASSED\n";
}

void testUpdateExistingKey() {
    LRUCache<int, int> cache(2);
    cache.put(1, 100);
    cache.put(2, 200);
    // Update key 1 (should also move it to MRU position)
    cache.put(1, 999);
    assert(cache.get(1).value() == 999);
    assert(cache.get(2).value() == 200);
    // Insert 3, evicts 2 (LRU since 1 was just updated)
    cache.put(3, 300);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 999);
    std::cout << "  testUpdateExistingKey PASSED\n";
}

void testErase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.erase(2) == true);
    assert(cache.size() == 2);
    assert(!cache.get(2).has_value());
    assert(cache.erase(99) == false); // non-existent
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
    std::cout << "  testErase PASSED\n";
}

void testEvictionAfterErase() {
    LRUCache<int, int> cache(2);
    cache.put(1, 1);
    cache.put(2, 2);
    cache.erase(1);
    cache.put(3, 3); // should not evict anything since size is 1
    assert(cache.get(2).value() == 2);
    assert(cache.get(3).value() == 3);
    assert(cache.size() == 2);
    std::cout << "  testEvictionAfterErase PASSED\n";
}

void testConcurrentAccess() {
    constexpr int CACHE_SIZE = 50;
    constexpr int NUM_THREADS = 4;
    constexpr int OPS_PER_THREAD = 500;

    LRUCache<int, int> cache(CACHE_SIZE);
    // Pre-populate
    for (int i = 0; i < CACHE_SIZE; ++i) {
        cache.put(i, i * 10);
    }

    std::thread threads[NUM_THREADS];
    for (int t = 0; t < NUM_THREADS; ++t) {
        threads[t] = std::thread([&cache, t]() {
            for (int i = 0; i < OPS_PER_THREAD; ++i) {
                int key = (t * OPS_PER_THREAD + i) % (CACHE_SIZE * 2);
                // Mix of operations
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

    // Verify consistency: size never exceeds capacity
    assert(cache.size() <= CACHE_SIZE);
    std::cout << "  testConcurrentAccess PASSED\n";
}

void testCapacityOne() {
    LRUCache<int, int> cache(1);
    cache.put(1, 1);
    assert(cache.get(1).value() == 1);
    cache.put(2, 2);
    assert(!cache.get(1).has_value());
    assert(cache.get(2).value() == 2);
    std::cout << "  testCapacityOne PASSED\n";
}

int main() {
    std::cout << "Running LRU Cache unit tests:\n";
    testBasicGetPut();
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testEvictionAfterErase();
    testCapacityOne();
    testConcurrentAccess();
    std::cout << "All tests PASSED.\n";
    return 0;
}
