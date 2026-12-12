#include <cassert>
#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <iostream>
#include <string>
#include <thread>
#include <vector>
#include <random>

template<typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    // Returns the value if key exists, std::nullopt otherwise.
    // Marks the key as most-recently-used.
    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        list_.splice(list_.begin(), list_, it->second);
        return it->second->second;
    }

    // Inserts or updates a key-value pair.
    // Evicts the least-recently-used item if capacity is exceeded.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing value and move to front
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        // Evict if at capacity
        if (list_.size() >= capacity_) {
            auto& back = list_.back();
            map_.erase(back.first);
            list_.pop_back();
        }
        // Insert new item at front
        list_.push_front({key, value});
        map_[key] = list_.begin();
    }

    // Erases a key. Returns true if the key was found and removed.
    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return list_.size();
    }

    std::size_t capacity() const { return capacity_; }

private:
    using ListEntry = std::pair<K, V>;
    std::size_t capacity_;
    std::list<ListEntry> list_; // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<ListEntry>::iterator> map_;
    mutable std::mutex mutex_;
};

// ─── Unit Tests ───────────────────────────────────────────────────────────────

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
    // Access key 1 to make it MRU: order becomes 1(MRU), 3, 2(LRU)
    cache.get(1);
    // Insert 4 → evicts key 2 (LRU)
    cache.put(4, 40);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
    assert(cache.size() == 3);
}

void test_update_existing_key() {
    LRUCache<int, int> cache(2);
    cache.put(1, 100);
    cache.put(2, 200);
    cache.put(1, 999); // update, should not increase size
    assert(cache.size() == 2);
    assert(cache.get(1).value() == 999);
    // Key 1 is now MRU, so key 2 is LRU
    cache.put(3, 300);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 999);
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.erase(2) == true);
    assert(cache.size() == 2);
    assert(!cache.get(2).has_value());
    assert(cache.erase(2) == false); // already erased
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
}

void test_capacity_one() {
    LRUCache<int, int> cache(1);
    cache.put(1, 10);
    assert(cache.get(1).value() == 10);
    cache.put(2, 20);
    assert(!cache.get(1).has_value());
    assert(cache.get(2).value() == 20);
    assert(cache.size() == 1);
}

void test_concurrent_access() {
    constexpr int CACHE_CAPACITY = 50;
    constexpr int NUM_THREADS = 4;
    constexpr int OPS_PER_THREAD = 1000;

    LRUCache<int, int> cache(CACHE_CAPACITY);

    std::vector<std::thread> threads;
    threads.reserve(NUM_THREADS);

    for (int t = 0; t < NUM_THREADS; ++t) {
        threads.emplace_back([&cache, t]() {
            std::mt19937 rng(static_cast<unsigned>(t * 31 + 42));
            for (int i = 0; i < OPS_PER_THREAD; ++i) {
                int key = static_cast<int>(rng() % 100);
                int op = static_cast<int>(rng() % 3);
                if (op == 0) {
                    cache.put(key, key * 10);
                } else if (op == 1) {
                    cache.get(key);
                } else {
                    cache.erase(key);
                }
            }
        });
    }

    for (auto& th : threads) th.join();

    // After concurrent ops, size should be valid
    assert(cache.size() <= CACHE_CAPACITY);
    std::cout << "All tests passed.\n";
}

int main() {
    test_basic_get_put();
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_capacity_one();
    test_concurrent_access();
    return 0;
}
