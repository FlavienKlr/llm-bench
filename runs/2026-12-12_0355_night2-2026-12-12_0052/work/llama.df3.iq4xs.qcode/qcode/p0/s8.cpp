#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>
#include <iostream>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        cache_.splice(cache_.begin(), cache_, it->second.spent_iter);
        return it->second.value;
    }

    void put(const K& key, const V& value) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing key
            it->second.value = value;
            cache_.splice(cache_.begin(), cache_, it->second.spent_iter);
            return;
        }
        if (cache_.size() >= capacity_) {
            // Evict least recently used (back of list)
            auto& back = cache_.back();
            map_.erase(back.key);
            cache_.pop_back();
        }
        // Insert at front
        cache_.push_front({key, value, cache_.begin()});
        map_[key] = std::move(cache_.front());
        // Fix the iterator stored in the list node
        cache_.front().spent_iter = cache_.begin();
    }

    bool erase(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        cache_.erase(it->second.spent_iter);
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
        K key;
        V value;
        typename std::list<Entry>::iterator spent_iter;
    };

    std::size_t capacity_;
    mutable std::shared_mutex mu_;
    std::list<Entry> cache_;
    std::unordered_map<K, Entry> map_;
};

// --- Unit Tests ---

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
    // Access 1 to make it recently used
    cache.get(1);
    // Insert 4 — should evict 2 (least recently used)
    cache.put(4, 40);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
}

void test_update_existing_key() {
    LRUCache<int, int> cache(2);
    cache.put(1, 100);
    cache.put(2, 200);
    cache.put(1, 999); // update, no eviction
    assert(cache.size() == 2);
    assert(cache.get(1).value() == 999);
    assert(cache.get(2).value() == 200);
}

void test_eviction_on_update_overflow() {
    LRUCache<int, int> cache(2);
    cache.put(1, 1);
    cache.put(2, 2);
    cache.get(1); // 1 is now MRU, 2 is LRU
    cache.put(3, 3); // should evict 2
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 1);
    assert(cache.get(3).value() == 3);
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.erase(2));
    assert(!cache.get(2).has_value());
    assert(cache.size() == 2);
    assert(!cache.erase(99)); // non-existent
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
}

void test_concurrent_access() {
    LRUCache<int, int> cache(10);
    constexpr int num_threads = 4;
    constexpr int ops_per_thread = 1000;
    std::vector<std::thread> threads;

    // Pre-populate
    for (int i = 0; i < 10; ++i) {
        cache.put(i, i * 10);
    }

    for (int t = 0; t < num_threads; ++t) {
        threads.emplace_back([&cache, t]() {
            for (int i = 0; i < ops_per_thread; ++i) {
                int key = (t * ops_per_thread + i) % 20;
                cache.put(key, key * 100 + t);
                cache.get(key);
                if (i % 5 == 0) {
                    cache.erase(key);
                }
            }
        });
    }

    for (auto& th : threads) {
        th.join();
    }

    // Should not exceed capacity
    assert(cache.size() <= cache.capacity());
}

void test_capacity_one() {
    LRUCache<int, int> cache(1);
    cache.put(1, 10);
    assert(cache.get(1).value() == 10);
    cache.put(2, 20); // evicts 1
    assert(!cache.get(1).has_value());
    assert(cache.get(2).value() == 20);
}

void test_get_promotes_key() {
    LRUCache<int, int> cache(2);
    cache.put(1, 1);
    cache.put(2, 2);
    cache.get(1);     // promotes 1, so 2 is LRU
    cache.put(3, 3);  // evicts 2
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 1);
    assert(cache.get(3).value() == 3);
}

int main() {
    test_basic_get_put();
    test_eviction_order();
    test_update_existing_key();
    test_eviction_on_update_overflow();
    test_erase();
    test_concurrent_access();
    test_capacity_one();
    test_get_promotes_key();
    std::cout << "All tests passed.\n";
    return 0;
}
