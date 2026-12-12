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
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        list_.splice(list_.begin(), list_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing key, move to front
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        if (list_.size() >= capacity_) {
            // Evict least recently used (back of list)
            map_.erase(list_.back().first);
            list_.pop_back();
        }
        list_.push_front({key, value});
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
    std::list<std::pair<K, V>> list_; // front = most recently used
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Test 1: Basic get/put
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

    // Test 2: Eviction order (LRU eviction)
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(3, 300);
        // Access 1 to make it recently used, then add 4 evicts 2
        cache.get(1);
        cache.put(4, 400);
        assert(cache.get(1).value() == 100);  // still present
        assert(!cache.get(2).has_value());    // evicted
        assert(cache.get(3).value() == 300);  // still present
        assert(cache.get(4).value() == 400);  // still present
    }

    // Test 3: Update existing key
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(1, 99); // update
        assert(cache.get(1).value() == 99);
        assert(cache.size() == 2); // no new entry added
    }

    // Test 4: Erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2) == true);
        assert(!cache.get(2).has_value());
        assert(cache.erase(2) == false); // already gone
        assert(cache.size() == 2);
    }

    // Test 5: Capacity eviction on full cache
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.put(3, 3); // evicts 1
        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == 2);
        assert(cache.get(3).value() == 3);
    }

    // Test 6: Concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        // Seed some values
        for (int i = 0; i < 50; ++i) {
            cache.put(i, i * 10);
        }

        std::thread t1([&]() {
            for (int i = 0; i < 200; ++i) {
                cache.put(i, i);
                cache.get(i % 60);
            }
        });
        std::thread t2([&]() {
            for (int i = 0; i < 200; ++i) {
                cache.get(i % 55);
                cache.put(100 + i, i);
            }
        });
        std::thread t3([&]() {
            for (int i = 0; i < 200; ++i) {
                cache.erase(i % 50);
                cache.get(i % 80);
            }
        });
        std::thread t4([&]() {
            for (int i = 0; i < 200; ++i) {
                cache.put(200 + i, i * 2);
                cache.get(200 + i);
                cache.erase(300 + i);
            }
        });

        t1.join();
        t2.join();
        t3.join();
        t4.join();

        // After concurrent ops, cache should still be valid
        assert(cache.size() <= 50);
    }

    std::cout << "All tests passed.\n";
    return 0;
}
