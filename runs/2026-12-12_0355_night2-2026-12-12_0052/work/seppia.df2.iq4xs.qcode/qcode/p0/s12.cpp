#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <cassert>
#include <thread>
#include <string>
#include <random>

template<typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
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
            map_.erase(list_.back().first);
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

void testEvictionOrder() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    // Evict key 1 (least recently used)
    cache.put(4, 40);
    assert(!cache.get(1).has_value());
    assert(cache.get(2).has_value());
    assert(cache.get(3).has_value());
    assert(cache.get(4).has_value());
}

void testAccessRefreshes() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    // Access key 1 to make it recently used
    cache.get(1);
    // Insert key 4, should evict key 2 (now LRU)
    cache.put(4, 40);
    assert(cache.get(1).has_value());
    assert(!cache.get(2).has_value());
    assert(cache.get(3).has_value());
    assert(cache.get(4).has_value());
}

void testUpdateExistingKey() {
    LRUCache<int, std::string> cache(2);
    cache.put(1, "one");
    cache.put(2, "two");
    // Update key 1, should refresh its position
    cache.put(1, "ONE");
    assert(cache.get(1).value() == "ONE");
    // Insert 3, should evict key 2 (LRU after update of 1)
    cache.put(3, "three");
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
    assert(!cache.erase(2));
    assert(cache.size() == 2);
    cache.put(4, 40);
    assert(cache.size() == 3);
    assert(cache.get(1).has_value());
    assert(cache.get(3).has_value());
    assert(cache.get(4).has_value());
}

void testConcurrentAccess() {
    LRUCache<int, int> cache(50);
    constexpr int numThreads = 4;
    constexpr int numOps = 1000;

    // Pre-populate
    for (int i = 0; i < 50; ++i) {
        cache.put(i, i * 10);
    }

    std::vector<std::thread> threads;
    for (int t = 0; t < numThreads; ++t) {
        threads.emplace_back([&cache, t]() {
            std::mt19937 rng(t);
            for (int i = 0; i < numOps; ++i) {
                int key = rng() % 100;
                int choice = rng() % 3;
                if (choice == 0) {
                    cache.put(key, key * 2);
                } else if (choice == 1) {
                    cache.get(key);
                } else {
                    cache.erase(key);
                }
            }
        });
    }
    for (auto& th : threads) th.join();
    // Just verify no crash and size respects capacity
    assert(cache.size() <= 50);
}

int main() {
    testEvictionOrder();
    testAccessRefreshes();
    testUpdateExistingKey();
    testErase();
    testConcurrentAccess();
    return 0;
}
