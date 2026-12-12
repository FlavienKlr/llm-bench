#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <cassert>
#include <thread>
#include <string>
#include <iostream>

template<typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        items_.splice(items_.begin(), items_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing key, move to front
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        if (items_.size() >= capacity_) {
            // Evict least recently used (back of list)
            map_.erase(items_.back().first);
            items_.pop_back();
        }
        items_.emplace_front(key, value);
        map_[key] = items_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second);
        map_.erase(it);
        return true;
    }

    size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return items_.size();
    }

private:
    size_t capacity_;
    std::mutex mutex_;
    std::list<std::pair<K, V>> items_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

void test_eviction_order() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    // Cache: [3, 2, 1] (front to back)
    // Access 1 to make it most recently used
    assert(cache.get(1).value() == 10);
    // Cache: [1, 3, 2]
    // Insert 4, evicts 2 (least recently used)
    cache.put(4, 40);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
    std::cout << "  eviction_order: PASSED\n";
}

void test_update_existing_key() {
    LRUCache<std::string, int> cache(2);
    cache.put("a", 1);
    cache.put("b", 2);
    // Update "a" to 100
    cache.put("a", 100);
    assert(cache.get("a").value() == 100);
    assert(cache.get("b").value() == 2);
    // Update should make "a" most recently used, so inserting "c" evicts "b"
    cache.put("c", 3);
    assert(!cache.get("b").has_value());
    assert(cache.get("a").value() == 100);
    assert(cache.get("c").value() == 3);
    std::cout << "  update_existing_key: PASSED\n";
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.erase(2) == true);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
    assert(cache.size() == 2);
    // Erase non-existent key
    assert(cache.erase(99) == false);
    std::cout << "  erase: PASSED\n";
}

void test_concurrent_access() {
    LRUCache<int, int> cache(50);
    constexpr int iterations = 2000;
    constexpr int num_threads = 4;

    // Pre-populate
    for (int i = 0; i < 50; ++i) cache.put(i, i * 10);

    std::thread threads[num_threads];
    for (int t = 0; t < num_threads; ++t) {
        threads[t] = std::thread([&cache, t]() {
            for (int i = 0; i < iterations; ++i) {
                int key = (t * iterations + i) % 100;
                cache.put(key, key + t);
                cache.get(key);
                if (i % 7 == 0) cache.erase(key);
            }
        });
    }
    for (auto& th : threads) th.join();
    // If no crash/deadlock, concurrency test passes
    std::cout << "  concurrent_access: PASSED\n";
}

int main() {
    std::cout << "Running LRU Cache tests:\n";
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_concurrent_access();
    std::cout << "All tests passed.\n";
    return 0;
}
