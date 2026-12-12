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
        order_.splice(order_.begin(), order_, it->second.it_node);
        return it->second.value;
    }

    bool get(const K& key, V& out) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.splice(order_.begin(), order_, it->second.it_node);
        out = it->second.value;
        return true;
    }

    void put(const K& key, const V& value) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing key
            it->second.value = value;
            order_.splice(order_.begin(), order_, it->second.it_node);
            return;
        }
        // Evict if at capacity
        if (map_.size() >= capacity_) {
            map_.erase(order_.back().first);
            order_.pop_back();
        }
        // Insert at front
        order_.emplace_front(key, Entry{value, {}});
        map_[key].it_node = order_.begin();
    }

    bool erase(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second.it_node);
        map_.erase(it);
        return true;
    }

    bool contains(const K& key) {
        std::shared_lock lock(mu_);
        return map_.find(key) != map_.end();
    }

    std::size_t size() {
        std::shared_lock lock(mu_);
        return map_.size();
    }

    std::size_t capacity() const { return capacity_; }

private:
    struct Entry {
        V value;
        std::list<std::pair<K, Entry>>::iterator it_node;
    };

    std::size_t capacity_;
    std::shared_mutex mu_;
    std::list<std::pair<K, Entry>> order_; // front = MRU, back = LRU
    std::unordered_map<K, Entry> map_;
};

void test_basic_get_put() {
    LRUCache<int, std::string> cache(2);
    cache.put(1, "one");
    cache.put(2, "two");

    auto v = cache.get(1);
    assert(v.has_value());
    assert(v.value() == "one");

    v = cache.get(2);
    assert(v.has_value());
    assert(v.value() == "two");

    v = cache.get(3);
    assert(!v.has_value());
    std::cout << "PASS: test_basic_get_put\n";
}

void test_eviction_order() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);

    // Access key 1 to make it MRU
    cache.get(1);

    // Insert 4, should evict LRU which is key 2
    cache.put(4, 40);

    assert(!cache.get(2).has_value());
    assert(cache.get(1).has_value());
    assert(cache.get(3).has_value());
    assert(cache.get(4).has_value());
    std::cout << "PASS: test_eviction_order\n";
}

void test_update_existing_key() {
    LRUCache<int, int> cache(2);
    cache.put(1, 10);
    cache.put(2, 20);

    // Update key 1 — should NOT cause eviction
    cache.put(1, 99);

    assert(cache.size() == 2);
    auto v = cache.get(1);
    assert(v.has_value());
    assert(v.value() == 99);
    assert(cache.get(2).has_value());
    std::cout << "PASS: test_update_existing_key\n";
}

void test_eviction_on_update_at_capacity() {
    LRUCache<int, int> cache(2);
    cache.put(1, 10);
    cache.put(2, 20);

    // Update existing key at capacity should not evict
    cache.put(1, 100);
    assert(cache.size() == 2);
    assert(cache.get(2).has_value());

    // Now insert new key, should evict key 2 (LRU since 1 was just updated)
    cache.put(3, 30);
    assert(cache.size() == 2);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).has_value());
    assert(cache.get(3).has_value());
    std::cout << "PASS: test_eviction_on_update_at_capacity\n";
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);

    assert(cache.erase(2));
    assert(!cache.get(2).has_value());
    assert(cache.size() == 2);

    // Erase non-existent key returns false
    assert(!cache.erase(99));
    assert(cache.size() == 2);

    // After erase, inserting new key should work without extra eviction
    cache.put(4, 40);
    assert(cache.get(1).has_value());
    assert(cache.get(3).has_value());
    assert(cache.get(4).has_value());
    std::cout << "PASS: test_erase\n";
}

void test_capacity_one() {
    LRUCache<int, int> cache(1);
    cache.put(1, 100);
    assert(cache.size() == 1);

    cache.put(2, 200);
    assert(cache.size() == 1);
    assert(!cache.get(1).has_value());
    assert(cache.get(2).has_value());
    std::cout << "PASS: test_capacity_one\n";
}

void test_concurrent_access() {
    LRUCache<int, int> cache(50);
    constexpr int NUM_THREADS = 4;
    constexpr int OPS_PER_THREAD = 1000;

    std::vector<std::thread> threads;
    std::atomic<int> errors{0};

    for (int t = 0; t < NUM_THREADS; ++t) {
        threads.emplace_back([&cache, &errors, t]() {
            for (int i = 0; i < OPS_PER_THREAD; ++i) {
                int key = (t * OPS_PER_THREAD + i) % 100;
                cache.put(key, i);

                auto val = cache.get(key);
                if (val.has_value()) {
                    // Value should exist and be reasonable
                    if (*val < 0) errors++;
                }

                if (i % 3 == 0) {
                    cache.erase(key);
                }

                // Exercise contains
                cache.contains(key);
                // Exercise size
                volatile auto sz = cache.size();
                (void)sz;
            }
        });
    }

    for (auto& t : threads) t.join();
    assert(errors == 0);
    assert(cache.size() <= cache.capacity());
    std::cout << "PASS: test_concurrent_access\n";
}

void test_concurrent_mixed_ops() {
    LRUCache<std::string, int> cache(10);
    constexpr int NUM_THREADS = 4;
    constexpr int OPS = 500;

    std::vector<std::thread> threads;
    for (int t = 0; t < NUM_THREADS; ++t) {
        threads.emplace_back([&cache, t]() {
            for (int i = 0; i < OPS; ++i) {
                std::string key = "key" + std::to_string(i % 20);
                if (i % 4 == 0) {
                    cache.put(key, t * OPS + i);
                } else if (i % 4 == 1) {
                    cache.get(key);
                } else if (i % 4 == 2) {
                    cache.erase(key);
                } else {
                    cache.contains(key);
                }
            }
        });
    }
    for (auto& t : threads) t.join();

    // Cache should still be consistent
    assert(cache.size() <= cache.capacity());
    std::cout << "PASS: test_concurrent_mixed_ops\n";
}

int main() {
    test_basic_get_put();
    test_eviction_order();
    test_update_existing_key();
    test_eviction_on_update_at_capacity();
    test_erase();
    test_capacity_one();
    test_concurrent_access();
    test_concurrent_mixed_ops();

    std::cout << "\nAll tests passed!\n";
    return 0;
}
