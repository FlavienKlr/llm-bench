#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t cap) : capacity_(cap) {}

    // Returns cached value or nullopt; refreshes recency on hit.
    std::optional<V> get(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most-recently-used)
        items_.splice(items_.begin(), items_, it->second.spine_it);
        return it->second.value;
    }

    // Insert or update; evicts LRU entry when capacity exceeded.
    void put(const K& key, const V& value) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing value, move to front
            it->second.value = value;
            items_.splice(items_.begin(), items_, it->second.spine_it);
            return;
        }
        if (items_.size() >= capacity_) {
            // Evict least-recently-used (back of list)
            map_.erase(items_.back().key);
            items_.pop_back();
        }
        items_.push_front({key, value, items_.begin()});
        map_[key] = {key, value, items_.begin()};
    }

    bool erase(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second.spine_it);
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
        typename std::list<Entry>::iterator spine_it;
    };

    std::size_t capacity_;
    mutable std::shared_mutex mu_;
    std::list<Entry> items_;                          // front = MRU, back = LRU
    std::unordered_map<K, Entry> map_;
};

// ─── Tests ──────────────────────────────────────────────────────────────────

void test_eviction_order() {
    LRUCache<int, std::string> cache(3);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");
    // Order (MRU→LRU): 3, 2, 1. Access 1 to make it MRU.
    assert(cache.get(1).value() == "one");
    // Order: 1, 3, 2. Inserting 4 evicts 2 (LRU).
    cache.put(4, "four");
    assert(cache.get(2) == std::nullopt);
    assert(cache.get(1).value() == "one");
    assert(cache.get(3).value() == "three");
    assert(cache.get(4).value() == "four");
    assert(cache.size() == 3);
}

void test_update_existing_key() {
    LRUCache<int, int> cache(2);
    cache.put(1, 10);
    cache.put(2, 20);
    // Update key 1 — should not evict anything, refreshes recency.
    cache.put(1, 99);
    assert(cache.get(1).value() == 99);
    assert(cache.get(2).value() == 20);
    assert(cache.size() == 2);
    // Key 2 is now LRU; inserting 3 should evict 2.
    cache.put(3, 30);
    assert(cache.get(2) == std::nullopt);
    assert(cache.get(1).value() == 99);
    assert(cache.get(3).value() == 30);
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 100);
    cache.put(2, 200);
    cache.put(3, 300);
    assert(cache.erase(2) == true);
    assert(cache.get(2) == std::nullopt);
    assert(cache.size() == 2);
    assert(cache.erase(99) == false);  // non-existent key
    // After erasing 2, LRU is 1. Insert 4 → evicts 1.
    cache.put(4, 400);
    assert(cache.get(1) == std::nullopt);
    assert(cache.get(3).value() == 300);
    assert(cache.get(4).value() == 400);
}

void test_concurrent_access() {
    LRUCache<int, int> cache(50);
    constexpr int kThreads = 4;
    constexpr int kOps     = 2000;

    std::vector<std::thread> threads;
    threads.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t) {
        threads.emplace_back([&cache, t]() {
            for (int i = 0; i < kOps; ++i) {
                int key = (t * kOps + i) % 200;
                if (i % 3 == 0) {
                    cache.put(key, key * 10);
                } else if (i % 3 == 1) {
                    cache.get(key);
                } else {
                    cache.erase(key);
                }
            }
        });
    }
    for (auto& th : threads) th.join();
    // Cache should still be within bounds and not crashed.
    assert(cache.size() <= cache.capacity());
}

void test_capacity_one() {
    LRUCache<int, int> cache(1);
    cache.put(1, 1);
    cache.put(2, 2);  // evicts 1
    assert(cache.get(1) == std::nullopt);
    assert(cache.get(2).value() == 2);
}

int main() {
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_capacity_one();
    test_concurrent_access();
    return 0;
}
