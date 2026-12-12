#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <thread>
#include <unordered_map>
#include <iostream>

template<typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Need unique lock to update order
        lock.unlock();
        std::unique_lock<std::shared_mutex> ulock(mutex_);
        // Re-check after re-locking (another thread might have erased)
        it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        items_.splice(items_.begin(), items_, it->second.second);
        return it->second.first;
    }

    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing
            it->second.first = value;
            items_.erase(it->second.second);
            items_.push_front({key, value});
            it->second.second = items_.begin();
            return;
        }
        if (items_.size() >= capacity_) {
            auto& back = items_.back();
            map_.erase(back.first);
            items_.pop_back();
        }
        items_.push_front({key, value});
        map_[key] = {value, items_.begin()};
    }

    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second.second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return map_.size();
    }

    bool contains(const K& key) {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return map_.find(key) != map_.end();
    }

private:
    std::size_t capacity_;
    std::shared_mutex mutex_;
    std::list<std::pair<K, V>> items_; // front = MRU
    std::unordered_map<K, std::pair<V, typename std::list<std::pair<K,V>>::iterator>> map_;
};

void testEvictionOrder() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    // Access 1 to make it not the LRU
    assert(cache.get(1).value() == 10);
    // Insert 4, should evict 2 (LRU)
    cache.put(4, 40);
    assert(!cache.contains(2));
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
    std::cout << "testEvictionOrder PASSED\n";
}

void testUpdateExisting() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(1, 100); // update
    assert(cache.get(1).value() == 100);
    assert(cache.size() == 2);
    // 1 is now MRU, 2 is LRU
    cache.put(3, 30);
    cache.put(4, 40); // should evict 2
    assert(!cache.contains(2));
    assert(cache.get(1).value() == 100);
    std::cout << "testUpdateExisting PASSED\n";
}

void testErase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.erase(2));
    assert(!cache.contains(2));
    assert(cache.size() == 2);
    assert(!cache.erase(99));
    // After erase, 1 and 3 remain; inserting should evict 1 (LRU)
    cache.put(4, 40);
    assert(!cache.contains(1));
    assert(cache.get(3).value() == 30);
    std::cout << "testErase PASSED\n";
}

void testConcurrentAccess() {
    LRUCache<int, int> cache(50);
    constexpr int numThreads = 4;
    constexpr int numOps = 500;

    // Pre-populate
    for (int i = 0; i < 50; ++i) {
        cache.put(i, i * 10);
    }

    std::thread threads[numThreads];
    for (int t = 0; t < numThreads; ++t) {
        threads[t] = std::thread([&cache, t]() {
            for (int i = 0; i < numOps; ++i) {
                int key = (t * numOps + i) % 100;
                if (i % 3 == 0) {
                    cache.put(key, key + t);
                } else if (i % 3 == 1) {
                    cache.get(key);
                } else {
                    cache.erase(key);
                }
            }
        });
    }
    for (int t = 0; t < numThreads; ++t) {
        threads[t].join();
    }
    // Just verify no crash and cache is consistent
    assert(cache.size() <= 50);
    std::cout << "testConcurrentAccess PASSED\n";
}

int main() {
    testEvictionOrder();
    testUpdateExisting();
    testErase();
    testConcurrentAccess();
    std::cout << "All tests passed.\n";
    return 0;
}
