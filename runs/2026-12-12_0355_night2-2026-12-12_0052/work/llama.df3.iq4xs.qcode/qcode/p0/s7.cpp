#include <list>
#include <unordered_map>
#include <optional>
#include <mutex>
#include <cassert>
#include <thread>
#include <string>
#include <iostream>

template<typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    // Returns cached value or nullopt if not present. Promotes on hit.
    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        list_.splice(list_.begin(), list_, it->second);
        return it->second->second;
    }

    // Inserts or updates key-value pair. Evicts LRU if over capacity.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        if (list_.size() == capacity_) {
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

    std::size_t capacity() const { return capacity_; }

private:
    std::size_t capacity_;
    std::mutex mutex_;
    std::list<std::pair<K, V>> list_; // front = MRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

void testBasicGetPut() {
    LRUCache<int, std::string> cache(2);
    cache.put(1, "one");
    cache.put(2, "two");
    assert(cache.get(1).value() == "one");
    assert(cache.get(2).value() == "two");
    assert(!cache.get(3).has_value());
    std::cout << "  testBasicGetPut PASSED\n";
}

void testEvictionOrder() {
    LRUCache<int, int> cache(3);
    cache.put(1, 100);
    cache.put(2, 200);
    cache.put(3, 300);
    // Access key 1 to make it recently used
    cache.get(1);
    // Insert 4 — should evict key 2 (LRU)
    cache.put(4, 400);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 100);
    assert(cache.get(3).value() == 300);
    assert(cache.get(4).value() == 400);
    std::cout << "  testEvictionOrder PASSED\n";
}

void testUpdateExisting() {
    LRUCache<int, int> cache(2);
    cache.put(1, 10);
    cache.put(2, 20);
    // Update key 1 — should not increase size, promotes key 1
    cache.put(1, 99);
    assert(cache.size() == 2);
    assert(cache.get(1).value() == 99);
    // Insert 3 — evicts key 2 (now LRU)
    cache.put(3, 30);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 99);
    std::cout << "  testUpdateExisting PASSED\n";
}

void testErase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.erase(2));
    assert(!cache.get(2).has_value());
    assert(cache.size() == 2);
    // Erase non-existent key
    assert(!cache.erase(99));
    // Can re-insert evicted key
    cache.put(2, 25);
    assert(cache.get(2).value() == 25);
    std::cout << "  testErase PASSED\n";
}

void testConcurrentAccess() {
    LRUCache<int, int> cache(50);
    constexpr int numThreads = 4;
    constexpr int opsPerThread = 5000;
    std::atomic<int> completed{0};

    auto worker = [&](int id) {
        for (int i = 0; i < opsPerThread; ++i) {
            int key = (id * opsPerThread + i) % 100;
            cache.put(key, key * 10 + i);
            cache.get(key);
            if (i % 7 == 0) cache.erase(key);
        }
        completed++;
    };

    std::thread threads[numThreads];
    for (int t = 0; t < numThreads; ++t) {
        threads[t] = std::thread(worker, t);
    }
    for (int t = 0; t < numThreads; ++t) {
        threads[t].join();
    }
    assert(completed == numThreads);
    // Cache should be consistent: size <= capacity
    assert(cache.size() <= cache.capacity());
    std::cout << "  testConcurrentAccess PASSED\n";
}

void testCapacityOne() {
    LRUCache<int, int> cache(1);
    cache.put(1, 10);
    assert(cache.get(1).value() == 10);
    cache.put(2, 20);
    assert(!cache.get(1).has_value());
    assert(cache.get(2).value() == 20);
    cache.put(2, 30);
    assert(cache.get(2).value() == 30);
    assert(cache.size() == 1);
    std::cout << "  testCapacityOne PASSED\n";
}

int main() {
    std::cout << "Running LRU Cache tests:\n";
    testBasicGetPut();
    testEvictionOrder();
    testUpdateExisting();
    testErase();
    testCapacityOne();
    testConcurrentAccess();
    std::cout << "All tests PASSED.\n";
    return 0;
}
