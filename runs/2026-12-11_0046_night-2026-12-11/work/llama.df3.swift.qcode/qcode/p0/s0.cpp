#include <cassert>
#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <thread>
#include <iostream>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front
        list_.splice(list_.begin(), list_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        if (list_.size() >= capacity_) {
            auto& back = list_.back();
            map_.erase(back.first);
            list_.pop_back();
        }
        list_.emplace_front(key, value);
        map_[key] = list_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mu_);
        return list_.size();
    }

private:
    std::size_t capacity_;
    mutable std::mutex mu_;
    std::list<std::pair<K, V>> list_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Test basic put/get
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        assert(cache.get(1).value() == 10);
        assert(cache.get(2).value() == 20);
        assert(!cache.get(3).has_value());
    }

    // Test eviction order
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.put(3, 3);
        // Access 1 to make it recently used
        cache.get(1);
        // Insert 4, should evict 2 (LRU)
        cache.put(4, 4);
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 1);
        assert(cache.get(3).value() == 3);
        assert(cache.get(4).value() == 4);
    }

    // Test update existing key
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(1, 999); // update
        assert(cache.get(1).value() == 999);
        assert(cache.size() == 2);
        cache.put(3, 300); // should evict 2, not 1
        assert(cache.get(1).value() == 999);
        assert(!cache.get(2).has_value());
    }

    // Test erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.put(3, 3);
        assert(cache.erase(2));
        assert(!cache.get(2).has_value());
        assert(!cache.erase(99));
        assert(cache.size() == 2);
    }

    // Test concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        // Pre-fill
        for (int i = 0; i < 50; ++i) cache.put(i, i * 10);

        std::thread t1([&]() {
            for (int i = 100; i < 200; ++i) cache.put(i, i);
        });
        std::thread t2([&]() {
            for (int i = 0; i < 50; ++i) cache.get(i);
        });
        std::thread t3([&]() {
            for (int i = 0; i < 30; ++i) cache.erase(i);
        });
        std::thread t4([&]() {
            for (int i = 0; i < 200; ++i) cache.get(i);
        });
        t1.join();
        t2.join();
        t3.join();
        t4.join();
        // Just verify size is within bounds after concurrent ops
        assert(cache.size() <= 50);
    }

    std::cout << "All tests passed.\n";
    return 0;
}
