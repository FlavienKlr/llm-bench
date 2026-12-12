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

    // Returns value if key exists, promotes to MRU. Empty optional otherwise.
    std::optional<V> get(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        order_.splice(order_.begin(), order_, it->second);
        return it->second->second;
    }

    // Insert or update key; evicts LRU if over capacity.
    void put(const K& key, const V& value) {
        std::unique_lock lock(mu_);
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
        order_.emplace_front(key, value);
        map_[key] = order_.begin();
    }

    bool erase(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock lock(mu_);
        return map_.size();
    }

    std::size_t capacity() const { return capacity_; }

private:
    std::size_t capacity_;
    mutable std::shared_mutex mu_;
    std::list<std::pair<K, V>> order_; // front = MRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

// ─── Unit Tests ──────────────────────────────────────────────────────────────

void test_eviction_order() {
    LRUCache<int, std::string> cache(3);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");
    // Access 1 to make 2 the LRU
    assert(cache.get(1).value() == "one");
    // Insert 4 → evicts 2
    cache.put(4, "four");
    assert(cache.get(2) == std::nullopt);
    assert(cache.get(1).value() == "one");
    assert(cache.get(3).value() == "three");
    assert(cache.get(4).value() == "four");
    assert(cache.size() == 3);
}

void test_update_existing_key() {
    LRUCache<int, int> cache(2);
    cache.put(1, 100);
    cache.put(2, 200);
    cache.put(1, 999); // update
    assert(cache.get(1).value() == 999);
    assert(cache.size() == 2);
    // 2 should still be present
    assert(cache.get(2).value() == 200);
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(10, 1);
    cache.put(20, 2);
    cache.put(30, 3);
    assert(cache.erase(20));
    assert(!cache.erase(20)); // already erased
    assert(cache.size() == 2);
    assert(cache.get(20) == std::nullopt);
    // After erasing 20, eviction should remove 10 next (oldest)
    cache.put(40, 4);
    assert(cache.get(10).value() == 1);
    cache.put(50, 5);
    assert(cache.get(10) == std::nullopt); // 10 was LRU
}

void test_concurrent_access() {
    LRUCache<int, int> cache(50);
    constexpr int num_threads = 4;
    constexpr int ops_per_thread = 10000;

    std::thread workers[num_threads];
    for (int t = 0; t < num_threads; ++t) {
        workers[t] = std::thread([&cache, t]() {
            for (int i = 0; i < ops_per_thread; ++i) {
                int key = (t * 13 + i) % 100;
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
    for (auto& th : workers) th.join();
    // Cache must still be in valid state, size <= capacity
    assert(cache.size() <= cache.capacity());
}

int main() {
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_concurrent_access();
    std::cout << "All LRU cache tests passed.\n";
    return 0;
}
