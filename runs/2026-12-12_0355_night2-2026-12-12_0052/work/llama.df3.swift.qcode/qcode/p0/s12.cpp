#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <cassert>
#include <thread>
#include <string>
#include <cstdio>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t cap) : capacity_(cap) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mx_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mx_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (order_.size() >= capacity_) {
            auto last = std::prev(order_.end());
            map_.erase(last->first);
            order_.pop_back();
        }
        order_.emplace_front(key, value);
        map_[key] = order_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mx_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mx_);
        return map_.size();
    }

private:
    std::size_t capacity_;
    std::list<std::pair<K, V>> order_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
    mutable std::mutex mx_;
};

// --------------- Tests ---------------

void test_eviction_order() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.get(1).value() == 10);  // 1 is now most recent
    cache.put(4, 40);                    // evicts 2 (LRU)
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
    printf("  PASS: eviction order\n");
}

void test_update_existing_key() {
    LRUCache<int, std::string> cache(2);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(1, "ONE");                // update, no eviction
    assert(cache.get(1).value() == "ONE");
    assert(cache.get(2).value() == "two");
    cache.put(3, "three");             // evicts 2 (LRU)
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == "ONE");
    printf("  PASS: update existing key\n");
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 100);
    cache.put(2, 200);
    cache.put(3, 300);
    assert(cache.erase(2));
    assert(!cache.get(2).has_value());
    assert(cache.size() == 2);
    assert(!cache.erase(99));           // non-existent
    cache.put(4, 400);                 // no eviction needed (size=2, cap=3)
    assert(cache.get(4).value() == 400);
    assert(cache.size() == 3);
    printf("  PASS: erase\n");
}

void test_concurrent_access() {
    LRUCache<int, int> cache(50);
    const int iterations = 5000;

    std::thread t1([&]() {
        for (int i = 0; i < iterations; ++i)
            cache.put(i % 100, i);
    });
    std::thread t2([&]() {
        for (int i = 0; i < iterations; ++i)
            cache.get(i % 100);
    });
    std::thread t3([&]() {
        for (int i = 0; i < iterations; ++i)
            cache.erase(i % 50);
    });
    std::thread t4([&]() {
        for (int i = 0; i < iterations; ++i)
            cache.put(i % 80, i * 2);
    });

    t1.join(); t2.join(); t3.join(); t4.join();
    assert(cache.size() <= 50);
    printf("  PASS: concurrent access (4 threads)\n");
}

int main() {
    printf("Running LRU cache tests:\n");
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_concurrent_access();
    printf("All tests passed.\n");
    return 0;
}
