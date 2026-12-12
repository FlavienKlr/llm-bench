#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <sstream>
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
        // Move to front (most recently used)
        items_.splice(items_.begin(), items_, it->second.splice_iter);
        return it->second.value;
    }

    void put(const K& key, const V& value) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing
            it->second.value = value;
            items_.splice(items_.begin(), items_, it->second.splice_iter);
            return;
        }
        if (items_.size() >= capacity_) {
            // Evict least recently used (back)
            auto& back = items_.back();
            map_.erase(back.key);
            items_.pop_back();
        }
        items_.push_front(Item{key, value});
        map_[key] = Item{key, value, items_.begin()};
        // Fix the front item's iterator
        items_.front().splice_iter = items_.begin();
    }

    bool erase(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second.splice_iter);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock lock(mu_);
        return map_.size();
    }

private:
    struct Item {
        K key;
        V value;
        std::list<Item>::iterator splice_iter;
    };

    std::size_t capacity_;
    mutable std::shared_mutex mu_;
    std::list<Item> items_;
    std::unordered_map<K, Item> map_;
};

void testBasicPutGet() {
    LRUCache<int, std::string> cache(3);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");
    assert(cache.get(1).value() == "one");
    assert(cache.get(2).value() == "two");
    assert(cache.get(3).value() == "three");
    assert(!cache.get(4).has_value());
}

void testEvictionOrder() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    // Access 1 to make it recently used
    cache.get(1);
    // Insert 4, should evict 2 (LRU)
    cache.put(4, 40);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
}

void testUpdateExistingKey() {
    LRUCache<int, int> cache(2);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(1, 99); // update, no eviction
    assert(cache.get(1).value() == 99);
    assert(cache.get(2).value() == 20);
    assert(cache.size() == 2);
}

void testErase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 100);
    cache.put(2, 200);
    assert(cache.erase(1) == true);
    assert(!cache.get(1).has_value());
    assert(cache.erase(1) == false);
    assert(cache.size() == 1);
    cache.put(3, 300);
    cache.put(4, 400); // evicts 2
    assert(!cache.get(2).has_value());
    assert(cache.get(3).value() == 300);
    assert(cache.get(4).value() == 400);
}

void testCapacityEviction() {
    LRUCache<int, int> cache(1);
    cache.put(1, 10);
    cache.put(2, 20); // evicts 1
    assert(!cache.get(1).has_value());
    assert(cache.get(2).value() == 20);
    assert(cache.size() == 1);
}

void testConcurrentAccess() {
    LRUCache<int, int> cache(50);
    constexpr int numThreads = 4;
    constexpr int opsPerThread = 500;

    std::vector<std::thread> threads;
    for (int t = 0; t < numThreads; ++t) {
        threads.emplace_back([&cache, t]() {
            for (int i = 0; i < opsPerThread; ++i) {
                int key = (t * opsPerThread + i) % 100;
                cache.put(key, key * 10 + t);
                cache.get(key);
                if (i % 7 == 0) {
                    cache.erase(key);
                }
            }
        });
    }
    for (auto& th : threads) th.join();

    // Just verify no crash and cache is consistent
    assert(cache.size() <= 50);
}

int main() {
    testBasicPutGet();
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testCapacityEviction();
    testConcurrentAccess();
    std::cout << "All tests passed." << std::endl;
    return 0;
}
