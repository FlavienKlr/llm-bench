#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <cassert>
#include <thread>
#include <string>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        list_.splice(list_.begin(), list_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        if (list_.size() >= capacity_) {
            auto& back = list_.back();
            map_.erase(back.first);
            list_.pop_back();
        }
        list_.emplace_front(key, value);
        map_[key] = list_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() {
        std::lock_guard<std::mutex> lock(mutex_);
        return list_.size();
    }

private:
    std::size_t capacity_;
    std::mutex mutex_;
    std::list<std::pair<K, V>> list_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

void testBasicGetPut() {
    LRUCache<int, std::string> cache(2);
    cache.put(1, "one");
    cache.put(2, "two");
    assert(cache.get(1).value() == "one");
    assert(cache.get(2).value() == "two");
    assert(!cache.get(3).has_value());
}

void testEvictionOrder() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    // Access 1, making 2 the LRU
    cache.get(1);
    // Insert 4, should evict 2
    cache.put(4, 40);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
}

void testUpdateExistingKey() {
    LRUCache<int, int> cache(2);
    cache.put(1, 100);
    cache.put(2, 200);
    cache.put(1, 999); // update existing, moves to front
    // Insert 3, should evict 2 (not 1)
    cache.put(3, 300);
    assert(cache.get(1).value() == 999);
    assert(!cache.get(2).has_value());
    assert(cache.get(3).value() == 300);
}

void testErase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.size() == 3);
    assert(cache.erase(2));
    assert(cache.size() == 2);
    assert(!cache.get(2).has_value());
    assert(!cache.erase(99));
    assert(cache.size() == 2);
    // After erase, 1 becomes LRU
    cache.put(4, 40);
    assert(!cache.get(1).has_value());
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
}

void testConcurrentAccess() {
    LRUCache<int, int> cache(50);
    constexpr int numThreads = 4;
    constexpr int opsPerThread = 500;

    std::thread threads[numThreads];
    for (int t = 0; t < numThreads; ++t) {
        threads[t] = std::thread([&cache, t]() {
            for (int i = 0; i < opsPerThread; ++i) {
                int key = (t * opsPerThread + i) % 80;
                cache.put(key, key * 10 + t);
                cache.get(key);
                if (i % 7 == 0) {
                    cache.erase(key);
                }
            }
        });
    }
    for (auto& th : threads) {
        th.join();
    }
    // Should not crash; size is bounded
    assert(cache.size() <= 50);
}

void testCapacityOne() {
    LRUCache<int, int> cache(1);
    cache.put(1, 1);
    assert(cache.get(1).value() == 1);
    cache.put(2, 2);
    assert(!cache.get(1).has_value());
    assert(cache.get(2).value() == 2);
    cache.put(2, 3); // update
    assert(cache.get(2).value() == 3);
    assert(cache.size() == 1);
}

int main() {
    testBasicGetPut();
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testCapacityOne();
    testConcurrentAccess();
    return 0;
}
