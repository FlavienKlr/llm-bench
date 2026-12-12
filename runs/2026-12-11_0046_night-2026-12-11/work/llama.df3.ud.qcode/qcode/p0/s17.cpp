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
    explicit LRUCache(std::size_t cap) : capacity_(cap) {}

    std::optional<V> get(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second.second);
        return it->second.first;
    }

    void put(const K& key, const V& value) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second.first = value;
            order_.splice(order_.begin(), order_, it->second.second);
            return;
        }
        if (map_.size() >= capacity_ && capacity_ > 0) {
            map_.erase(order_.back().first);
            order_.pop_back();
        }
        order_.push_front(key);
        map_[key] = {value, order_.begin()};
    }

    bool erase(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second.second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock lock(mu_);
        return map_.size();
    }

    bool contains(const K& key) {
        std::shared_lock lock(mu_);
        return map_.find(key) != map_.end();
    }

private:
    std::size_t capacity_;
    mutable std::shared_mutex mu_;
    std::list<K> order_; // front = MRU, back = LRU
    std::unordered_map<K, std::pair<V, typename std::list<K>::iterator>> map_;
};

// --------------- Tests ---------------

void test_basic_get_put() {
    LRUCache<int, std::string> cache(3);
    cache.put(1, "one");
    cache.put(2, "two");
    assert(cache.get(1).value() == "one");
    assert(cache.get(3) == std::nullopt);
    cache.put(3, "three");
    assert(cache.size() == 3);
}

void test_eviction_order() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    // Access key 1 so it becomes MRU; key 2 becomes LRU
    cache.get(1);
    cache.put(4, 40); // should evict key 2 (LRU)
    assert(cache.get(1).has_value());
    assert(!cache.get(2).has_value());
    assert(cache.get(3).has_value());
    assert(cache.get(4).has_value());
}

void test_update_existing_key() {
    LRUCache<int, int> cache(2);
    cache.put(1, 100);
    cache.put(2, 200);
    cache.put(1, 999); // update, no eviction
    assert(cache.get(1).value() == 999);
    assert(cache.size() == 2);
    cache.put(3, 300); // evict key 2 (LRU after 1 was updated)
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 999);
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.erase(2) == true);
    assert(cache.erase(2) == false);
    assert(cache.size() == 2);
    assert(!cache.get(2).has_value());
    cache.put(4, 40); // no eviction needed since size < capacity
    assert(cache.size() == 3);
}

void test_eviction_after_access_refresh() {
    LRUCache<int, int> cache(2);
    cache.put(1, 1);
    cache.put(2, 2);
    cache.get(1); // 1 becomes MRU, 2 becomes LRU
    cache.put(3, 3); // evict 2
    assert(!cache.get(2).has_value());
    assert(cache.get(1).has_value());
    assert(cache.get(3).has_value());
}

void test_concurrent_access() {
    LRUCache<int, int> cache(50);
    // Pre-fill
    for (int i = 0; i < 50; ++i) cache.put(i, i * 10);

    constexpr int num_threads = 4;
    constexpr int iterations = 2000;
    std::vector<std::thread> threads;

    for (int t = 0; t < num_threads; ++t) {
        threads.emplace_back([&cache, t]() {
            for (int i = 0; i < iterations; ++i) {
                int key = (t * iterations + i) % 200;
                cache.put(key, i);
                cache.get(key);
                if (i % 7 == 0) cache.erase(key);
            }
        });
    }
    for (auto& th : threads) th.join();

    // Should still be within capacity
    assert(cache.size() <= 50);
}

void test_capacity_one() {
    LRUCache<int, int> cache(1);
    cache.put(1, 1);
    assert(cache.get(1).value() == 1);
    cache.put(2, 2);
    assert(!cache.get(1).has_value());
    assert(cache.get(2).value() == 2);
}

int main() {
    test_basic_get_put();
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_eviction_after_access_refresh();
    test_concurrent_access();
    test_capacity_one();
    std::cout << "All tests passed.\n";
    return 0;
}
