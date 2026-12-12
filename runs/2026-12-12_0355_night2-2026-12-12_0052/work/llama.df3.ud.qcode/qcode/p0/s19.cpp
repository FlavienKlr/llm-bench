#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <iostream>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (map_.size() >= capacity_) {
            map_.erase(order_.back().first);
            order_.pop_back();
        }
        order_.push_front({key, value});
        map_[key] = order_.begin();
    }

    bool erase(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock lock(mu_);
        return map_.size();
    }

private:
    std::size_t capacity_;
    mutable std::shared_mutex mu_;
    std::list<std::pair<K, V>> order_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

void testBasicGetPut() {
    LRUCache<int, std::string> cache(3);
    assert(!cache.get(1).has_value());
    cache.put(1, "one");
    cache.put(2, "two");
    assert(cache.get(1).value() == "one");
    assert(cache.get(2).value() == "two");
    assert(cache.size() == 2);
    std::cout << "  testBasicGetPut passed\n";
}

void testEviction() {
    LRUCache<int, int> cache(3);
    cache.put(1, 1);
    cache.put(2, 2);
    cache.put(3, 3);
    cache.put(4, 4); // evicts 1
    assert(!cache.get(1).has_value());
    assert(cache.get(2).value() == 2);
    assert(cache.get(3).value() == 3);
    assert(cache.get(4).value() == 4);
    std::cout << "  testEviction passed\n";
}

void testEvictionOrder() {
    LRUCache<int, int> cache(3);
    cache.put(1, 1);
    cache.put(2, 2);
    cache.put(3, 3);
    cache.get(1);       // 1 is now most recent
    cache.put(4, 4);    // evicts 2 (LRU)
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 1);
    assert(cache.get(3).value() == 3);
    std::cout << "  testEvictionOrder passed\n";
}

void testUpdateExistingKey() {
    LRUCache<int, int> cache(2);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(1, 100); // update, should not evict
    assert(cache.size() == 2);
    assert(cache.get(1).value() == 100);
    cache.put(3, 30); // evicts 2
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 100);
    assert(cache.get(3).value() == 30);
    std::cout << "  testUpdateExistingKey passed\n";
}

void testErase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 1);
    cache.put(2, 2);
    cache.put(3, 3);
    assert(cache.erase(2));
    assert(!cache.erase(2));
    assert(cache.size() == 2);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 1);
    cache.put(4, 4); // evicts 1 (LRU)
    assert(cache.get(3).value() == 3);
    assert(cache.get(4).value() == 4);
    std::cout << "  testErase passed\n";
}

void testConcurrency() {
    LRUCache<int, int> cache(50);
    constexpr int numThreads = 4;
    constexpr int opsPerThread = 1000;

    // Pre-populate
    for (int i = 0; i < 50; ++i) {
        cache.put(i, i * 10);
    }

    std::thread threads[numThreads];
    for (int t = 0; t < numThreads; ++t) {
        threads[t] = std::thread([&cache, t]() {
            for (int i = 0; i < opsPerThread; ++i) {
                int key = (t * opsPerThread + i) % 200;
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
    assert(cache.size() <= 50);
    std::cout << "  testConcurrency passed\n";
}

int main() {
    std::cout << "Running LRU Cache tests:\n";
    testBasicGetPut();
    testEviction();
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrency();
    std::cout << "All tests passed!\n";
    return 0;
}
