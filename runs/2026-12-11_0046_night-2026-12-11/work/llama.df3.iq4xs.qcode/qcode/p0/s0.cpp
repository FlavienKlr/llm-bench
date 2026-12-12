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
    explicit LRUCache(std::size_t capacity) : cap_(capacity) {}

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
        if (order_.size() >= cap_) {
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
    std::size_t cap_;
    mutable std::shared_mutex mu_;
    std::list<std::pair<K, V>> order_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

void testEviction() {
    LRUCache<int, std::string> c(2);
    c.put(1, "one");
    c.put(2, "two");
    // Order: [2, 1]
    c.get(1);              // touch 1 -> [1, 2]
    c.put(3, "three");     // evict 2 -> [3, 1]
    assert(!c.get(2).has_value());
    assert(c.get(1).value() == "one");
    assert(c.get(3).value() == "three");
    assert(c.size() == 2);
}

void testUpdateExistingKey() {
    LRUCache<int, int> c(3);
    c.put(1, 10);
    c.put(2, 20);
    c.put(1, 99); // update
    assert(c.get(1).value() == 99);
    assert(c.size() == 2);
    // 1 is most recently used
    c.put(3, 30);
    c.put(4, 40); // should evict 2
    assert(!c.get(2).has_value());
    assert(c.get(1).value() == 99);
}

void testErase() {
    LRUCache<int, int> c(3);
    c.put(1, 100);
    c.put(2, 200);
    c.put(3, 300);
    assert(c.erase(2));
    assert(!c.get(2).has_value());
    assert(!c.erase(2)); // already erased
    assert(c.size() == 2);
    assert(c.get(1).value() == 100);
    assert(c.get(3).value() == 300);
}

void testCapacityOne() {
    LRUCache<int, int> c(1);
    c.put(1, 1);
    assert(c.get(1).value() == 1);
    c.put(2, 2);
    assert(!c.get(1).has_value());
    assert(c.get(2).value() == 2);
}

void testConcurrentAccess() {
    LRUCache<int, int> cache(50);
    // Seed some values
    for (int i = 0; i < 20; ++i) cache.put(i, i * 10);

    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t) {
        threads.emplace_back([&cache, t]() {
            for (int i = 0; i < 500; ++i) {
                int key = (t * 500 + i) % 100;
                cache.put(key, i);
                cache.get(key);
                if (i % 3 == 0) cache.erase(key);
            }
        });
    }
    for (auto& th : threads) th.join();
    // Verify cache size never exceeds capacity
    assert(cache.size() <= 50);
}

int main() {
    testEviction();
    testUpdateExistingKey();
    testErase();
    testCapacityOne();
    testConcurrentAccess();
    std::cout << "All tests passed.\n";
    return 0;
}
