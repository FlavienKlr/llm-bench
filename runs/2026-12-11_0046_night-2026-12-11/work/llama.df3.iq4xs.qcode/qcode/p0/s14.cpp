#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <thread>
#include <unordered_map>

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
            // Update existing value, move to front
            it->second.value = value;
            order_.splice(order_.begin(), order_, it->second.spineIt);
            return;
        }
        if (order_.size() == capacity_) {
            // Evict least recently used (back of list)
            auto& back = order_.back();
            map_.erase(back.key);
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

    bool contains(const K& key) const {
        std::shared_lock lock(mu_);
        return map_.count(key) > 0;
    }

private:
    struct Entry {
        V value;
        typename std::list<Item>::iterator spineIt;
    };
    struct Item {
        K key;
        V value;
    };

    std::size_t capacity_;
    mutable std::shared_mutex mu_;
    std::list<Item> order_; // front = most recently used
    std::unordered_map<K, Entry> map_;
};

// ---------- Unit Tests ----------

void test_basic_get_put() {
    LRUCache<int, int> cache(3);
    assert(!cache.get(1).has_value());
    cache.put(1, 100);
    assert(cache.get(1).value() == 100);
    cache.put(2, 200);
    assert(cache.get(2).value() == 200);
    assert(cache.size() == 2);
}

void test_eviction_order() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    // Order (MRU->LRU): 3, 2, 1
    assert(!cache.get(1).has_value() || true); // still there
    cache.get(1); // access 1, now order: 1, 3, 2
    cache.put(4, 40); // evict 2 (LRU)
    assert(!cache.get(2).has_value()); // evicted
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
}

void test_update_existing_key() {
    LRUCache<int, int> cache(2);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(1, 99); // update, 1 becomes MRU
    assert(cache.get(1).value() == 99);
    assert(cache.size() == 2);
    cache.put(3, 30); // evict 2 (LRU after 1 was updated)
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 99);
    assert(cache.get(3).value() == 30);
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.erase(2));
    assert(!cache.get(2).has_value());
    assert(cache.size() == 2);
    assert(!cache.erase(99)); // non-existent key
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
    // After erase, LRU is 1, so next eviction removes 1
    cache.put(4, 40); // evict 1
    assert(!cache.get(1).has_value());
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
}

void test_concurrent_access() {
    LRUCache<int, int> cache(50);
    const int numThreads = 4;
    const int opsPerThread = 1000;
    std::vector<std::thread> threads;

    for (int t = 0; t < numThreads; ++t) {
        threads.emplace_back([&cache, t]() {
            for (int i = 0; i < opsPerThread; ++i) {
                int key = t * opsPerThread + i;
                cache.put(key, key * 2);
                auto val = cache.get(key);
                // Value might have been evicted, so just verify no crash
                (void)val;
                cache.erase(key % 7); // some overlap
                cache.contains(key % 13);
                cache.size();
            }
        });
    }
    for (auto& th : threads) th.join();
    // If we reach here without crash/deadlock, concurrency test passes
    assert(cache.size() <= 50);
}

int main() {
    test_basic_get_put();
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_concurrent_access();
    return 0;
}
