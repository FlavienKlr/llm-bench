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
        std::shared_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Need upgrade to unique for list reordering
        lock.unlock();
        std::unique_lock<std::shared_mutex> ulock(mutex_);
        list_.splice(list_.begin(), list_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            list_.erase(it->second);
            map_.erase(it);
        }
        if (map_.size() >= capacity_) {
            auto& back = list_.back();
            map_.erase(back.first);
            list_.pop_back();
        }
        list_.emplace_front(key, value);
        map_[key] = list_.begin();
    }

    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return map_.size();
    }

    bool empty() const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return map_.empty();
    }

private:
    std::size_t capacity_;
    mutable std::shared_mutex mutex_;
    std::list<std::pair<K, V>> list_;  // front = most recently used
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

void testBasicGetPut() {
    LRUCache<int, std::string> cache(3);
    assert(cache.get(1) == std::nullopt);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");
    assert(cache.get(1).value() == "one");
    assert(cache.get(2).value() == "two");
    assert(cache.get(3).value() == "three");
    assert(cache.size() == 3);
}

void testEviction() {
    LRUCache<int, int> cache(2);
    cache.put(1, 10);
    cache.put(2, 20);
    // Access 1 to make it most recently used
    assert(cache.get(1).value() == 10);
    // Insert 3, should evict 2 (LRU)
    cache.put(3, 30);
    assert(cache.get(2) == std::nullopt);
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
}

void testUpdateExistingKey() {
    LRUCache<int, int> cache(2);
    cache.put(1, 10);
    cache.put(2, 20);
    // Update key 1, should not increase size
    cache.put(1, 100);
    assert(cache.size() == 2);
    assert(cache.get(1).value() == 100);
    // Key 1 is now most recently used, so 2 should be evicted next
    cache.put(3, 30);
    assert(cache.get(2) == std::nullopt);
    assert(cache.get(1).value() == 100);
    assert(cache.get(3).value() == 30);
}

void testErase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.erase(2));
    assert(!cache.erase(2));  // already erased
    assert(cache.size() == 2);
    assert(cache.get(2) == std::nullopt);
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
}

void testEvictionOrder() {
    LRUCache<int, int> cache(3);
    cache.put(1, 1);
    cache.put(2, 2);
    cache.put(3, 3);
    // Access order: 1, 2, 3 -> LRU is 1
    // Touch 2, now LRU is 3... no, let's think:
    // After puts: order (MRU->LRU): 3, 2, 1
    // get(2) makes order: 2, 3, 1 -> wait, let me redo
    // get(1): order becomes 1, 3, 2 (1 is MRU, LRU is 2)
    assert(cache.get(1).value() == 1);
    // Order: 1, 3, 2 (MRU->LRU)
    assert(cache.get(2).value() == 2);
    // Order: 2, 1, 3 (MRU->LRU)
    // Now insert 4, evicts 3 (LRU)
    cache.put(4, 4);
    assert(cache.get(3) == std::nullopt);
    assert(cache.get(1).value() == 1);
    assert(cache.get(2).value() == 2);
    assert(cache.get(4).value() == 4);
}

void testEmptyAndSingleCapacity() {
    LRUCache<int, int> cache(1);
    cache.put(1, 100);
    assert(cache.get(1).value() == 100);
    cache.put(2, 200);  // evicts 1
    assert(cache.get(1) == std::nullopt);
    assert(cache.get(2).value() == 200);
    assert(cache.size() == 1);
}

void testConcurrentAccess() {
    constexpr int numThreads = 4;
    constexpr int opsPerThread = 1000;
    LRUCache<int, int> cache(50);

    std::thread threads[numThreads];
    for (int t = 0; t < numThreads; ++t) {
        threads[t] = std::thread([&cache, t]() {
            for (int i = 0; i < opsPerThread; ++i) {
                int key = (t * opsPerThread + i) % 200;
                cache.put(key, key * 10);
                auto val = cache.get(key);
                (void)val;
                if (i % 7 == 0) {
                    cache.erase(key);
                }
                // Ensure size never exceeds capacity
                assert(cache.size() <= 50);
            }
        });
    }
    for (int t = 0; t < numThreads; ++t) {
        threads[t].join();
    }
    // Final consistency check
    assert(cache.size() <= 50);
    assert(!cache.empty());
}

void testConcurrentMixedWorkload() {
    LRUCache<int, int> cache(20);
    std::atomic<int> totalOps{0};

    std::thread writers([](LRUCache<int, int>& c) {
        for (int i = 0; i < 500; ++i) {
            c.put(i % 40, i);
        }
    }, std::ref(cache));

    std::thread readers([](LRUCache<int, int>& c) {
        for (int i = 0; i < 500; ++i) {
            c.get(i % 40);
        }
    }, std::ref(cache));

    std::thread erasers([](LRUCache<int, int>& c) {
        for (int i = 0; i < 200; ++i) {
            c.erase(i % 15);
        }
    }, std::ref(cache));

    std::thread mixed([](LRUCache<int, int>& c) {
        for (int i = 0; i < 500; ++i) {
            c.put(i + 100, i);
            c.get(i);
        }
    }, std::ref(cache));

    writers.join();
    readers.join();
    erasers.join();
    mixed.join();
    assert(cache.size() <= 20);
}

int main() {
    testBasicGetPut();
    testEviction();
    testUpdateExistingKey();
    testErase();
    testEvictionOrder();
    testEmptyAndSingleCapacity();
    testConcurrentAccess();
    testConcurrentMixedWorkload();
    return 0;
}
