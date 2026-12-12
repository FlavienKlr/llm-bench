#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <thread>
#include <unordered_map>
#include <string>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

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
        if (map_.size() >= capacity_) {
            auto last = std::prev(order_.end());
            map_.erase(last->first);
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

    std::size_t capacity() const { return capacity_; }

private:
    std::size_t capacity_;
    mutable std::shared_mutex mu_;
    std::list<K> order_;
    std::unordered_map<K, std::pair<V, typename std::list<K>::iterator>> map_;
};

void testBasicGetPut() {
    LRUCache<int, std::string> cache(2);
    assert(!cache.get(1).has_value());
    cache.put(1, "one");
    cache.put(2, "two");
    assert(cache.get(1).value() == "one");
    assert(cache.get(2).value() == "two");
    assert(cache.size() == 2);
}

void testEvictionOrder() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.size() == 3);
    // Access key 1 to make it recently used
    assert(cache.get(1).value() == 10);
    // Insert 4 evicts key 2 (least recently used)
    cache.put(4, 40);
    assert(cache.size() == 3);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
}

void testUpdateExistingKey() {
    LRUCache<int, std::string> cache(2);
    cache.put(1, "old");
    cache.put(2, "two");
    cache.put(1, "updated");
    assert(cache.size() == 2);
    assert(cache.get(1).value() == "updated");
    // Key 1 is now most recent; inserting 3 should evict 2
    cache.put(3, "three");
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == "updated");
    assert(cache.get(3).value() == "three");
}

void testErase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 100);
    cache.put(2, 200);
    cache.put(3, 300);
    assert(cache.erase(2));
    assert(!cache.get(2).has_value());
    assert(cache.size() == 2);
    assert(!cache.erase(99));
    assert(cache.get(1).value() == 100);
    assert(cache.get(3).value() == 300);
}

void testEvictionAfterErase() {
    LRUCache<int, int> cache(2);
    cache.put(1, 1);
    cache.put(2, 2);
    cache.erase(1);
    cache.put(3, 3);
    // No eviction needed since we erased one; size stays 2
    assert(cache.size() == 2);
    assert(cache.get(2).value() == 2);
    assert(cache.get(3).value() == 3);
}

void testConcurrentAccess() {
    LRUCache<int, int> cache(10);
    constexpr int numThreads = 4;
    constexpr int opsPerThread = 1000;

    std::thread threads[numThreads];
    for (int t = 0; t < numThreads; ++t) {
        threads[t] = std::thread([&cache, t]() {
            for (int i = 0; i < opsPerThread; ++i) {
                int key = (t * opsPerThread + i) % 50;
                cache.put(key, i);
                cache.get(key);
                if (i % 5 == 0) cache.erase(key + 1);
            }
        });
    }
    for (auto& th : threads) th.join();
    assert(cache.size() <= cache.capacity());
}

void testCapacityOne() {
    LRUCache<int, int> cache(1);
    cache.put(1, 10);
    assert(cache.get(1).value() == 10);
    cache.put(2, 20);
    assert(!cache.get(1).has_value());
    assert(cache.get(2).value() == 20);
    cache.put(2, 25);
    assert(cache.get(2).value() == 25);
    assert(cache.size() == 1);
}

void testStringKeys() {
    LRUCache<std::string, double> cache(2);
    cache.put("alpha", 1.1);
    cache.put("beta", 2.2);
    assert(cache.get("alpha").value() == 1.1);
    cache.put("gamma", 3.3); // evicts "beta"
    assert(!cache.get("beta").has_value());
    assert(cache.get("alpha").value() == 1.1);
    assert(cache.get("gamma").value() == 3.3);
}

int main() {
    testBasicGetPut();
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testEvictionAfterErase();
    testCapacityOne();
    testStringKeys();
    testConcurrentAccess();
    return 0;
}
