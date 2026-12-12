#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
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
        // Move to front (most recently used)
        order_.splice(order_.begin(), order_, it->second.spineIt);
        return it->second.value;
    }

    void put(const K& key, const V& value) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second.value = value;
            order_.splice(order_.begin(), order_, it->second.spineIt);
            return;
        }
        if (order_.size() >= capacity_) {
            map_.erase(order_.back().first);
            order_.pop_back();
        }
        order_.push_front({key, value});
        map_[key] = {value, order_.begin()};
    }

    bool erase(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second.spineIt);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock lock(mu_);
        return map_.size();
    }

private:
    struct Entry {
        V value;
        typename std::list<std::pair<K, V>>::iterator spineIt;
    };
    std::size_t capacity_;
    mutable std::shared_mutex mu_;
    std::list<std::pair<K, V>> order_; // front = most recently used
    std::unordered_map<K, Entry> map_;
};

// ─── Tests ───────────────────────────────────────────────────────────────────

void testBasicGetPut() {
    LRUCache<int, std::string> c(2);
    assert(!c.get(1).has_value());
    c.put(1, "one");
    c.put(2, "two");
    assert(c.get(1).value() == "one");
    assert(c.get(2).value() == "two");
    assert(c.size() == 2);
}

void testEvictionOrder() {
    LRUCache<int, int> c(3);
    c.put(1, 10);
    c.put(2, 20);
    c.put(3, 30);
    // Access key 1 so it becomes most recently used
    c.get(1);
    // Insert key 4 → evicts key 2 (least recently used)
    c.put(4, 40);
    assert(c.size() == 3);
    assert(!c.get(2).has_value());
    assert(c.get(1).value() == 10);
    assert(c.get(3).value() == 30);
    assert(c.get(4).value() == 40);
}

void testUpdateExistingKey() {
    LRUCache<int, int> c(2);
    c.put(1, 100);
    c.put(2, 200);
    c.put(1, 999); // update, not evict
    assert(c.size() == 2);
    assert(c.get(1).value() == 999);
    // key 1 is now most recently used, so key 2 should be evicted next
    c.put(3, 300);
    assert(!c.get(2).has_value());
    assert(c.get(1).value() == 999);
}

void testErase() {
    LRUCache<int, int> c(3);
    c.put(1, 10);
    c.put(2, 20);
    c.put(3, 30);
    assert(c.erase(2));
    assert(!c.get(2).has_value());
    assert(c.size() == 2);
    assert(!c.erase(99)); // non-existent
    // After erase, capacity available
    c.put(4, 40);
    assert(c.size() == 3);
}

void testConcurrentAccess() {
    constexpr int N = 4;
    constexpr int ITER = 5000;
    LRUCache<int, int> cache(50);
    std::thread threads[N];

    for (int t = 0; t < N; ++t) {
        threads[t] = std::thread([&cache, t]() {
            for (int i = 0; i < ITER; ++i) {
                int key = (t * ITER + i) % 200;
                cache.put(key, key * 10);
                cache.get(key);
                if (i % 7 == 0) cache.erase(key + 1);
            }
        });
    }
    for (auto& th : threads) th.join();
    // Just ensure no crash / data race; cache is in valid state
    assert(cache.size() <= 50);
}

int main() {
    testBasicGetPut();
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrentAccess();
    std::cout << "All tests passed.\n";
}
