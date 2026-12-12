#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <thread>
#include <unordered_map>
#include <iostream>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        items_.splice(items_.begin(), items_, it->second.iterator);
        return it->second.value;
    }

    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing key
            it->second.value = value;
            items_.splice(items_.begin(), items_, it->second.iterator);
            return;
        }
        if (items_.size() >= capacity_) {
            // Evict least recently used (back of list)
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
        items_.erase(it->second.iterator);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return map_.size();
    }

    std::size_t capacity() const { return capacity_; }

private:
    struct Entry {
        V value;
        typename std::list<std::pair<K, V>>::iterator iterator;
    };

    std::size_t capacity_;
    mutable std::shared_mutex mutex_;
    std::list<std::pair<K, V>> items_; // front = MRU, back = LRU
    std::unordered_map<K, Entry> map_;
};

// ---------- Unit Tests ----------

void testEvictionOrder() {
    LRUCache<int, std::string> cache(3);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");
    // Access 1 to make it recently used, so 2 becomes LRU
    assert(cache.get(1).value() == "one");
    // Insert 4 -> should evict 2 (LRU)
    cache.put(4, "four");
    assert(cache.get(2) == std::nullopt);
    assert(cache.get(1).value() == "one");
    assert(cache.get(3).value() == "three");
    assert(cache.get(4).value() == "four");
    assert(cache.size() == 3);
    std::cout << "  testEvictionOrder PASSED\n";
}

void testUpdateExistingKey() {
    LRUCache<int, int> cache(2);
    cache.put(1, 100);
    cache.put(2, 200);
    // Update key 1 — should not increase size
    cache.put(1, 999);
    assert(cache.size() == 2);
    assert(cache.get(1).value() == 999);
    // Updating should also make it MRU
    cache.put(3, 300); // evicts 2 (LRU)
    assert(cache.get(2) == std::nullopt);
    assert(cache.get(1).value() == 999);
    std::cout << "  testUpdateExistingKey PASSED\n";
}

void testErase() {
    LRUCache<int, int> cache(3);
    cache.put(10, 1);
    cache.put(20, 2);
    cache.put(30, 3);
    assert(cache.erase(20) == true);
    assert(cache.get(20) == std::nullopt);
    assert(cache.size() == 2);
    assert(cache.erase(99) == false);
    // After erase, eviction should target next LRU
    cache.put(40, 4); // evicts 10
    assert(cache.get(10) == std::nullopt);
    assert(cache.get(30).value() == 3);
    assert(cache.get(40).value() == 4);
    std::cout << "  testErase PASSED\n";
}

void testConcurrentAccess() {
    LRUCache<int, int> cache(50);
    constexpr int NUM_THREADS = 4;
    constexpr int OPS_PER_THREAD = 1000;

    // Pre-populate
    for (int i = 0; i < 25; ++i) {
        cache.put(i, i * 10);
    }

    std::vector<std::thread> threads;
    for (int t = 0; t < NUM_THREADS; ++t) {
        threads.emplace_back([&cache, t]() {
            for (int i = 0; i < OPS_PER_THREAD; ++i) {
                int key = (t * OPS_PER_THREAD + i) % 200;
                if (i % 3 == 0) {
                    cache.put(key, key * 2);
                } else if (i % 3 == 1) {
                    cache.get(key);
                } else {
                    cache.erase(key);
                }
            }
        });
    }
    for (auto& th : threads) th.join();

    // Cache should not exceed capacity
    assert(cache.size() <= cache.capacity());
    std::cout << "  testConcurrentAccess PASSED\n";
}

int main() {
    std::cout << "Running LRU Cache tests:\n";
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrentAccess();
    std::cout << "All tests passed!\n";
    return 0;
}
