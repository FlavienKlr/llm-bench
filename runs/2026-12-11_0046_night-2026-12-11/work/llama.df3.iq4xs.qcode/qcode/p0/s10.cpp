#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        items_.splice(items_.begin(), items_, it->second.spill);
        return it->second.value;
    }

    void put(const K& key, const V& value) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing key
            it->second.value = value;
            items_.splice(items_.begin(), items_, it->second.spill);
            return;
        }
        // Evict if at capacity
        if (items_.size() >= capacity_) {
            auto& back = items_.back();
            map_.erase(back.key);
            items_.pop_back();
        }
        // Insert new key at front
        items_.push_front({key, value});
        map_[key] = {items_.begin(), std::optional<V>{value}};
    }

    bool erase(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second.spill);
        map_.erase(it);
        return true;
    }

    bool contains(const K& key) {
        std::shared_lock lock(mu_);
        return map_.find(key) != map_.end();
    }

    std::size_t size() const {
        std::shared_lock lock(mu_);
        return items_.size();
    }

    std::size_t capacity() const { return capacity_; }

private:
    struct Entry {
        K key;
        V value;
    };
    using SpillIt = std::list<Entry>::iterator;

    struct MapValue {
        SpillIt spill;
        std::optional<V> value;
    };

    std::size_t capacity_;
    mutable std::shared_mutex mu_;
    std::list<Entry> items_;  // front = MRU, back = LRU
    std::unordered_map<K, MapValue> map_;
};

// ─── Unit Tests ───────────────────────────────────────────────────────────────

void testBasicGetPut() {
    LRUCache<int, std::string> cache(3);
    assert(!cache.get(1).has_value());
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");
    assert(cache.get(1).value() == "one");
    assert(cache.get(2).value() == "two");
    assert(cache.get(3).value() == "three");
    assert(cache.size() == 3);
}

void testEvictionOrder() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    // Access key 1 to make it MRU: order is 1(MRU), 3, 2(LRU)
    cache.get(1);
    // Insert 4 → evicts LRU which is key 2
    cache.put(4, 40);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
    assert(cache.size() == 3);
}

void testEvictionAfterUpdate() {
    LRUCache<int, int> cache(2);
    cache.put(1, 100);
    cache.put(2, 200);
    // Update key 1 → it becomes MRU, key 2 is LRU
    cache.put(1, 999);
    cache.put(3, 300); // evicts key 2
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 999);
    assert(cache.get(3).value() == 300);
}

void testErase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    assert(cache.erase(2));
    assert(!cache.get(2).has_value());
    assert(!cache.erase(2)); // already erased
    assert(cache.get(1).value() == 10);
    assert(cache.size() == 1);
}

void testEvictionAfterErase() {
    LRUCache<int, int> cache(2);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.erase(1);
    cache.put(3, 30);
    // Should not have evicted anything since size was 1 before insert
    assert(cache.get(2).value() == 20);
    assert(cache.get(3).value() == 30);
}

void testConcurrentAccess() {
    LRUCache<int, int> cache(100);
    // Pre-populate
    for (int i = 0; i < 50; ++i) cache.put(i, i * 10);

    auto worker = [&cache](int id) {
        std::mt19937 rng(static_cast<unsigned>(id));
        for (int i = 0; i < 1000; ++i) {
            int key = rng() % 200;
            if (rng() % 3 == 0) {
                cache.put(key, key + id);
            } else {
                cache.get(key); // may or may not find it
            }
        }
    };

    std::vector<std::thread> threads;
    threads.reserve(4);
    for (int t = 0; t < 4; ++t) threads.emplace_back(worker, t);
    for (auto& t : threads) t.join();

    // After concurrent ops, cache should still be valid
    assert(cache.size() <= cache.capacity());
    // Spot-check that the cache didn't corrupt
    cache.put(999, 42);
    assert(cache.get(999).value() == 42);
}

void testCapacityOne() {
    LRUCache<int, int> cache(1);
    cache.put(1, 10);
    assert(cache.get(1).value() == 10);
    cache.put(2, 20);
    assert(!cache.get(1).has_value());
    assert(cache.get(2).value() == 20);
    assert(cache.size() == 1);
}

int main() {
    testBasicGetPut();
    testEvictionOrder();
    testEvictionAfterUpdate();
    testErase();
    testEvictionAfterErase();
    testCapacityOne();
    testConcurrentAccess();
    return 0;
}
