#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <sstream>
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
        order_.splice(order_.begin(), order_, it->second.second);
        return it->second.first;
    }

    void put(const K& key, const V& value) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second.first = value;
            order_.splice(order_.begin(), order_, it->second.second);
            return;
        }
        if (order_.size() >= capacity_) {
            auto last = std::prev(order_.end());
            map_.erase(last->first);
            order_.pop_back();
        }
        order_.push_front({key, value});
        map_[key] = {value, order_.begin()};
    }

    bool erase(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second.second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock lock(mu_);
        return map_.size();
    }

    bool contains(const K& key) const {
        std::shared_lock lock(mu_);
        return map_.find(key) != map_.end();
    }

private:
    using ListIt = typename std::list<std::pair<K, V>>::iterator;
    std::size_t capacity_;
    mutable std::shared_mutex mu_;
    std::list<std::pair<K, V>> order_;
    std::unordered_map<K, std::pair<V, ListIt>> map_;
};

int main() {
    // Basic put/get
    {
        LRUCache<int, std::string> cache(3);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(3, "three");
        assert(cache.get(1).value() == "one");
        assert(cache.get(2).value() == "two");
        assert(cache.get(3).value() == "three");
        assert(!cache.get(4).has_value());
    }

    // Eviction order
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        // Access 1 to make 2 the LRU
        cache.get(1);
        // Insert 4, should evict 2 (LRU)
        cache.put(4, 40);
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
        assert(cache.get(4).value() == 40);
    }

    // Update existing key
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(1, 100); // update
        assert(cache.size() == 2);
        assert(cache.get(1).value() == 100);
        // 2 is now LRU, inserting 3 evicts 2
        cache.put(3, 30);
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 100);
    }

    // Erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2));
        assert(!cache.erase(2)); // already erased
        assert(cache.size() == 2);
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
    }

    // Capacity 1
    {
        LRUCache<int, int> cache(1);
        cache.put(1, 100);
        cache.put(2, 200);
        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == 200);
    }

    // Concurrent access from 4 threads
    {
        LRUCache<int, int> cache(100);
        // Pre-populate
        for (int i = 0; i < 50; ++i) cache.put(i, i * 10);

        std::thread t1([&]() {
            for (int i = 0; i < 1000; ++i) {
                cache.put(i, i);
                cache.get(i % 150);
            }
        });
        std::thread t2([&]() {
            for (int i = 0; i < 1000; ++i) {
                cache.get(i % 200);
                cache.put(i + 2000, i);
            }
        });
        std::thread t3([&]() {
            for (int i = 0; i < 1000; ++i) {
                cache.erase(i % 100);
                cache.put(i + 3000, i);
            }
        });
        std::thread t4([&]() {
            for (int i = 0; i < 1000; ++i) {
                cache.contains(i % 150);
                cache.get(i % 300);
                cache.put(i + 4000, i);
            }
        });
        t1.join();
        t2.join();
        t3.join();
        t4.join();
        // Size should not exceed capacity
        assert(cache.size() <= 100);
    }

    std::cout << "All tests passed.\n";
    return 0;
}
