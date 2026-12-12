#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <sstream>
#include <thread>
#include <unordered_map>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {
        assert(capacity > 0 && "Capacity must be positive");
    }

    std::optional<V> get(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move accessed item to front (most recently used)
        order_.splice(order_.begin(), order_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing key: move to front, update value
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        // Evict if at capacity
        if (map_.size() >= capacity_) {
            auto& back = order_.back();
            map_.erase(back.first);
            order_.pop_back();
        }
        // Insert new key at front
        order_.emplace_front(key, value);
        map_[key] = order_.begin();
    }

    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return map_.size();
    }

    std::size_t capacity() const { return capacity_; }

private:
    std::size_t capacity_;
    mutable std::shared_mutex mutex_;
    std::list<std::pair<K, V>> order_;  // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

// ─── Tests ───────────────────────────────────────────────────────────────────

void test_basic_get_put() {
    LRUCache<int, std::string> cache(2);
    assert(!cache.get(1).has_value());
    cache.put(1, "one");
    cache.put(2, "two");
    assert(cache.get(1).value() == "one");
    assert(cache.get(2).value() == "two");
    assert(cache.size() == 2);
}

void test_eviction_order() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    // Access key 1 to make it MRU; key 2 is now LRU
    assert(cache.get(1).value() == 10);
    // Insert 4 → evicts key 2 (LRU)
    cache.put(4, 40);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
    assert(cache.size() == 3);
}

void test_eviction_full_cycle() {
    LRUCache<int, int> cache(2);
    cache.put(1, 1);
    cache.put(2, 2);
    assert(cache.get(1).value() == 1);  // 1 is MRU
    cache.put(3, 3);                     // evicts 2
    assert(!cache.get(2).has_value());
    cache.put(4, 4);                     // evicts 1 (LRU now)
    assert(!cache.get(1).has_value());
    assert(cache.get(3).value() == 3);
    assert(cache.get(4).value() == 4);
}

void test_update_existing_key() {
    LRUCache<int, int> cache(2);
    cache.put(1, 10);
    cache.put(2, 20);
    // Update key 1 — becomes MRU
    cache.put(1, 100);
    assert(cache.get(1).value() == 100);
    // Insert 3 → evicts key 2 (now LRU)
    cache.put(3, 30);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 100);
    assert(cache.get(3).value() == 30);
    assert(cache.size() == 2);
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.erase(2));
    assert(!cache.get(2).has_value());
    assert(!cache.erase(2));  // double erase returns false
    assert(cache.size() == 2);
    // Fill back up
    cache.put(4, 40);
    assert(cache.size() == 3);
    // LRU is now 1 (not erased, not accessed recently)
    assert(!cache.get(1).has_value() || cache.get(3).has_value());
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
}

void test_concurrent_access() {
    constexpr int CAPACITY = 50;
    constexpr int NUM_THREADS = 4;
    constexpr int OPS_PER_THREAD = 5000;

    LRUCache<int, int> cache(CAPACITY);
    std::vector<std::thread> threads;

    for (int t = 0; t < NUM_THREADS; ++t) {
        threads.emplace_back([&cache, t]() {
            for (int i = 0; i < OPS_PER_THREAD; ++i) {
                int key = (t * OPS_PER_THREAD + i) % (NUM_THREADS * 200);
                switch (i % 3) {
                    case 0: cache.put(key, key * 10); break;
                    case 1: cache.get(key);           break;
                    default: cache.erase(key);         break;
                }
            }
        });
    }
    for (auto& th : threads) th.join();
    // If we get here without crash/deadlock, concurrency test passes
    assert(cache.size() <= CAPACITY);
}

int main() {
    test_basic_get_put();
    test_eviction_order();
    test_eviction_full_cycle();
    test_update_existing_key();
    test_erase();
    test_concurrent_access();

    // Final stress: capacity=1
    {
        LRUCache<int, int> cache(1);
        cache.put(1, 100);
        assert(cache.get(1).value() == 100);
        cache.put(2, 200);
        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == 200);
        cache.put(2, 999);  // update
        assert(cache.get(2).value() == 999);
        assert(cache.size() == 1);
    }

    return 0;
}
