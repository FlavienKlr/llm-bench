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
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        items_.splice(items_.begin(), items_, it->second.second);
        return it->second.first;
    }

    void put(const K& key, const V& value) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing value
            it->second.first = value;
            items_.splice(items_.begin(), items_, it->second.second);
            return;
        }
        if (items_.size() >= capacity_) {
            // Evict least recently used (back of list)
            map_.erase(items_.back().first);
            items_.pop_back();
        }
        items_.push_front({key, value});
        map_[key] = {value, items_.begin()};
    }

    bool erase(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second.second);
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
    std::list<std::pair<K, V>> items_;
    std::unordered_map<K, std::pair<V, typename std::list<std::pair<K, V>>::iterator>> map_;
};

// ─── Unit Tests ───────────────────────────────────────────────────────────────

void testBasicGetPut() {
    LRUCache<int, int> cache(3);
    assert(!cache.get(1).has_value());
    cache.put(1, 100);
    assert(cache.get(1).value() == 100);
    cache.put(2, 200);
    assert(cache.get(2).value() == 200);
    assert(cache.size() == 2);
}

void testEvictionOrder() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    // Access 1 to make it recently used
    cache.get(1);
    // Insert 4, should evict 2 (least recently used)
    cache.put(4, 40);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
    assert(cache.size() == 3);
}

void testUpdateExistingKey() {
    LRUCache<int, std::string> cache(2);
    cache.put(1, std::string("one"));
    cache.put(2, std::string("two"));
    cache.put(1, std::string("ONE"));  // update
    assert(cache.get(1).value() == "ONE");
    assert(cache.size() == 2);
    // Accessing 1 made it recent; inserting 3 evicts 2
    cache.put(3, std::string("three"));
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == "ONE");
    assert(cache.get(3).value() == "three");
}

void testErase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.erase(2));
    assert(!cache.get(2).has_value());
    assert(!cache.erase(2));  // already erased
    assert(cache.size() == 2);
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
}

void testEvictionAfterErase() {
    LRUCache<int, int> cache(2);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.erase(1);
    cache.put(3, 30);  // no eviction needed, size was 1
    assert(cache.size() == 2);
    assert(cache.get(2).value() == 20);
    assert(cache.get(3).value() == 30);
}

void testConcurrentAccess() {
    LRUCache<int, int> cache(100);
    constexpr int numThreads = 4;
    constexpr int opsPerThread = 1000;

    // Seed some values
    for (int i = 0; i < 50; ++i) {
        cache.put(i, i * 10);
    }

    std::thread threads[numThreads];
    for (int t = 0; t < numThreads; ++t) {
        threads[t] = std::thread([&cache, t]() {
            for (int i = 0; i < opsPerThread; ++i) {
                int key = (t * opsPerThread + i) % 200;
                cache.put(key, key * t);
                cache.get(key);
                if (i % 10 == 0) {
                    cache.erase((key + 1) % 200);
                }
            }
        });
    }
    for (auto& th : threads) {
        th.join();
    }
    // Cache should not exceed capacity
    assert(cache.size() <= cache.capacity());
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
    testUpdateExistingKey();
    testErase();
    testEvictionAfterErase();
    testConcurrentAccess();
    testCapacityOne();
    return 0;
}
