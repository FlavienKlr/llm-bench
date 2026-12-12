#include <cassert>
#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <thread>
#include <iostream>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        list_.splice(list_.begin(), list_, it->second.iterator);
        return it->second.value;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing key
            it->second.value = value;
            list_.splice(list_.begin(), list_, it->second.iterator);
            return;
        }
        // Evict if at capacity
        if (list_.size() >= capacity_) {
            auto& back = list_.back();
            map_.erase(back.first);
            list_.pop_back();
        }
        // Insert new entry at front
        list_.emplace_front(key, value);
        map_[key] {value, list_.begin()};
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second.iterator);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mtx_);
        return list_.size();
    }

    std::size_t capacity() const { return capacity_; }

    // Expose order for testing (most-recent first)
    std::vector<K> order() const {
        std::lock_guard<std::mutex> lock(mtx_);
        std::vector<K> result;
        result.reserve(list_.size());
        for (auto& [k, v] : list_) result.push_back(k);
        return result;
    }

private:
    struct Entry {
        V value;
        typename std::list<std::pair<K, V>>::iterator iterator;
    };

    std::size_t capacity_;
    mutable std::mutex mtx_;
    std::list<std::pair<K, V>> list_;  // front = MRU, back = LRU
    std::unordered_map<K, Entry> map_;
};

// ─── Tests ───────────────────────────────────────────────────────────────────

void test_basic_get_put() {
    LRUCache<int, int> cache(3);
    cache.put(1, 100);
    cache.put(2, 200);
    cache.put(3, 300);
    assert(cache.get(1).value() == 100);
    assert(cache.get(2).value() == 200);
    assert(cache.get(3).value() == 300);
    assert(!cache.get(4).has_value());
}

void test_eviction_order() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    // Access 1 to make it MRU → order: 1, 3, 2
    cache.get(1);
    // Insert 4 → evicts LRU which is 2
    cache.put(4, 40);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
}

void test_update_existing_key() {
    LRUCache<int, int> cache(2);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(1, 99);  // update
    assert(cache.get(1).value() == 99);
    // 1 is now MRU, 2 is LRU
    cache.put(3, 30);  // evicts 2
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 99);
    assert(cache.get(3).value() == 30);
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.erase(2) == true);
    assert(!cache.get(2).has_value());
    assert(cache.size() == 2);
    // Erase non-existent
    assert(cache.erase(99) == false);
    // After erase, eviction picks next LRU
    cache.put(4, 40);  // evicts 1 (LRU now)
    assert(!cache.get(1).has_value());
    assert(cache.get(3).value() == 30);
}

void test_concurrent_access() {
    LRUCache<int, int> cache(50);
    constexpr int num_threads = 4;
    constexpr int ops_per_thread = 5000;

    // Pre-populate some keys
    for (int i = 0; i < 20; ++i) cache.put(i, i * 10);

    std::thread threads[num_threads];
    for (int t = 0; t < num_threads; ++t) {
        threads[t] = std::thread([&cache, t]() {
            for (int i = 0; i < ops_per_thread; ++i) {
                int key = (t * ops_per_thread + i) % 100;
                if (i % 3 == 0) {
                    cache.put(key, key * 100 + t);
                } else if (i % 3 == 1) {
                    cache.get(key);
                } else {
                    cache.erase(key);
                }
            }
        });
    }
    for (auto& th : threads) th.join();

    // Cache should still be valid and within capacity
    assert(cache.size() <= cache.capacity());
    std::cout << "Concurrent test passed. Final size: " << cache.size() << "\n";
}

void test_capacity_one() {
    LRUCache<int, int> cache(1);
    cache.put(1, 10);
    assert(cache.get(1).value() == 10);
    cache.put(2, 20);
    assert(!cache.get(1).has_value());
    assert(cache.get(2).value() == 20);
}

int main() {
    test_basic_get_put();
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_capacity_one();
    test_concurrent_access();
    std::cout << "All tests passed.\n";
    return 0;
}
