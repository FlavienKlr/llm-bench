#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <iostream>

template<typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t cap) : capacity_(cap) {}

    std::optional<V> get(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (order_.size() >= capacity_ && capacity_ > 0) {
            map_.erase(order_.back().first);
            order_.pop_back();
        }
        if (capacity_ == 0) return;
        order_.emplace_front(key, value);
        map_[key] = order_.begin();
    }

    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second);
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
    mutable std::shared_mutex mutex_;
    std::list<std::pair<K, V>> order_; // front = most recently used
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

void test_eviction_order() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    // Evict nothing yet; access 1 to make it recently used
    cache.get(1);
    cache.put(4, 40); // should evict 2 (LRU)
    assert(!cache.contains(2));
    assert(cache.contains(1));
    assert(cache.contains(3));
    assert(cache.contains(4));
    assert(cache.get(1).value() == 10);
}

void test_update_existing_key() {
    LRUCache<std::string, int> cache(2);
    cache.put("a", 1);
    cache.put("b", 2);
    cache.put("a", 100); // update
    assert(cache.get("a").value() == 100);
    assert(cache.size() == 2);
    cache.put("c", 3); // evict "b" since "a" was recently used
    assert(!cache.contains("b"));
    assert(cache.contains("a"));
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    assert(cache.erase(1) == true);
    assert(!cache.contains(1));
    assert(cache.size() == 1);
    assert(cache.erase(99) == false);
}

void test_concurrent_access() {
    LRUCache<int, int> cache(50);
    constexpr int numThreads = 4;
    constexpr int opsPerThread = 500;

    std::thread threads[numThreads];
    for (int t = 0; t < numThreads; ++t) {
        threads[t] = std::thread([&cache, t]() {
            for (int i = 0; i < opsPerThread; ++i) {
                int key = (t * 100 + i) % 200;
                cache.put(key, key * 10);
                cache.get(key);
                if (i % 5 == 0) cache.erase(key);
            }
        });
    }
    for (auto& th : threads) th.join();
    // Just verify no crash and size invariant
    assert(cache.size() <= 50);
}

int main() {
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_concurrent_access();
    std::cout << "All tests passed.\n";
    return 0;
}
