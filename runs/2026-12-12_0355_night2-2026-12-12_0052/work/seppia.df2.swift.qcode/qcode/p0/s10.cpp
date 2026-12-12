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
    explicit LRUCache(std::size_t cap) : cap_(cap) {}

    std::optional<V> get(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second.it);
        return it->second.val;
    }

    void put(const K& key, const V& val) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second.val = val;
            order_.splice(order_.begin(), order_, it->second.it);
            return;
        }
        if (map_.size() >= cap_) evict_lru();
        order_.push_front(key);
        map_[key] = Entry{val, order_.begin()};
    }

    bool erase(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second.it);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock lock(mu_);
        return map_.size();
    }

private:
    struct Entry {
        V val;
        std::list<K>::iterator it;
    };

    void evict_lru() {
        if (order_.empty()) return;
        map_.erase(order_.back());
        order_.pop_back();
    }

    std::size_t cap_;
    mutable std::shared_mutex mu_;
    std::list<K> order_;  // front = MRU, back = LRU
    std::unordered_map<K, Entry> map_;
};

// ---- Unit Tests ----

void test_eviction_order() {
    LRUCache<int, std::string> cache(3);
    cache.put(1, "a");
    cache.put(2, "b");
    cache.put(3, "c");
    // Access 1 to make it MRU: order = [1,3,2]
    auto v = cache.get(1);
    assert(v.has_value() && *v == "a");
    // Insert 4, evicts LRU which is 2
    cache.put(4, "d");
    assert(cache.size() == 3);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).has_value());
    assert(cache.get(3).has_value());
    assert(cache.get(4).has_value());
}

void test_update_existing() {
    LRUCache<int, int> cache(2);
    cache.put(1, 10);
    cache.put(2, 20);
    // Update key 1 — should become MRU, no eviction
    cache.put(1, 99);
    assert(cache.size() == 2);
    auto v = cache.get(1);
    assert(v.has_value() && *v == 99);
    // Now LRU is 2
    cache.put(3, 30);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).has_value());
    assert(cache.get(3).has_value());
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 1);
    cache.put(2, 2);
    cache.put(3, 3);
    assert(cache.erase(2));
    assert(cache.size() == 2);
    assert(!cache.get(2).has_value());
    assert(!cache.erase(2));  // already gone
    assert(cache.get(1).has_value());
    assert(cache.get(3).has_value());
}

void test_concurrent_access() {
    constexpr int numThreads = 4;
    constexpr int opsPerThread = 500;
    LRUCache<int, int> cache(50);

    std::vector<std::thread> threads;
    for (int t = 0; t < numThreads; ++t) {
        threads.emplace_back([&cache, t]() {
            for (int i = 0; i < opsPerThread; ++i) {
                int key = (t * opsPerThread + i) % 100;
                if (i % 3 == 0) {
                    cache.put(key, t * 1000 + i);
                } else if (i % 3 == 1) {
                    cache.get(key);  // may or may not hit
                } else {
                    cache.erase(key);
                }
            }
        });
    }
    for (auto& th : threads) th.join();
    // Just verifying no crash/deadlock; size should be <= capacity
    assert(cache.size() <= 50);
}

int main() {
    test_eviction_order();
    test_update_existing();
    test_erase();
    test_concurrent_access();
    return 0;
}
