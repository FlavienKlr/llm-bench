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
        std::shared_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // We need unique lock for list reordering
        lock.unlock();
        std::unique_lock<std::shared_mutex> ulock(mutex_);
        items_.splice(items_.begin(), items_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            items_.erase(it->second);
            map_.erase(it);
        }
        if (map_.size() >= capacity_) {
            auto& back = items_.back();
            map_.erase(back.first);
            items_.pop_back();
        }
        items_.emplace_front(key, value);
        map_[key] = items_.begin();
    }

    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second);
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
    std::list<std::pair<K, V>> items_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

void test_basic_get_put() {
    LRUCache<int, std::string> cache(3);
    assert(!cache.contains(1));
    cache.put(1, "one");
    cache.put(2, "two");
    auto v = cache.get(1);
    assert(v.has_value() && *v == "one");
    assert(cache.size() == 2);
    std::cout << "PASS: test_basic_get_put\n";
}

void test_eviction_order() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    // Access 1 to make it recently used, then insert 4 which evicts 2
    auto v = cache.get(1);
    assert(v.has_value());
    cache.put(4, 40);
    assert(cache.size() == 3);
    assert(!cache.contains(2));  // evicted
    assert(cache.contains(1));
    assert(cache.contains(3));
    assert(cache.contains(4));
    std::cout << "PASS: test_eviction_order\n";
}

void test_update_existing() {
    LRUCache<int, int> cache(2);
    cache.put(1, 100);
    cache.put(2, 200);
    cache.put(1, 999);  // update
    auto v = cache.get(1);
    assert(v.has_value() && *v == 999);
    assert(cache.size() == 2);
    // 2 is now LRU
    cache.put(3, 300);
    assert(!cache.contains(2));
    assert(cache.contains(1));
    assert(cache.contains(3));
    std::cout << "PASS: test_update_existing\n";
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 1);
    cache.put(2, 2);
    cache.put(3, 3);
    assert(cache.erase(2));
    assert(!cache.contains(2));
    assert(cache.size() == 2);
    assert(!cache.erase(99));
    std::cout << "PASS: test_erase\n";
}

void test_concurrent_access() {
    LRUCache<int, int> cache(50);
    constexpr int num_threads = 4;
    constexpr int ops_per_thread = 5000;
    std::thread threads[num_threads];

    for (int t = 0; t < num_threads; ++t) {
        threads[t] = std::thread([&cache, t]() {
            for (int i = 0; i < ops_per_thread; ++i) {
                int key = (t * ops_per_thread + i) % 100;
                cache.put(key, key * 10 + t);
                cache.get(key);
                if (i % 7 == 0) cache.erase(key);
            }
        });
    }
    for (auto& t : threads) t.join();
    assert(cache.size() <= 50);
    std::cout << "PASS: test_concurrent_access\n";
}

void test_capacity_one() {
    LRUCache<std::string, int> cache(1);
    cache.put("a", 1);
    cache.put("b", 2);
    assert(!cache.contains("a"));
    assert(cache.contains("b"));
    std::cout << "PASS: test_capacity_one\n";
}

int main() {
    test_basic_get_put();
    test_eviction_order();
    test_update_existing();
    test_erase();
    test_capacity_one();
    test_concurrent_access();
    std::cout << "All tests passed.\n";
    return 0;
}
