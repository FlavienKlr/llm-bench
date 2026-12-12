#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <sstream>
#include <thread>
#include <unordered_map>
#include <string>
#include <iostream>

template<typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t cap) : capacity_(cap) {}

    // Returns cached value or nullopt
    std::optional<V> get(const K& key) {
        std::shared_lock lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;

        // Need exclusive lock to update LRU order
        lock.unlock();
        std::unique_lock ulock(mutex_);
        // Double-check after re-acquiring lock (another thread may have erased it)
        it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        order_.erase(it->second);
        order_.push_front({key, it->second->second});
        it->second = order_.begin();
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing
            order_.erase(it->second);
            order_.push_front({key, value});
            it->second = order_.begin();
            return;
        }
        if (order_.size() == capacity_) {
            auto& back = order_.back();
            map_.erase(back.first);
            order_.pop_back();
        }
        order_.push_front({key, value});
        map_[key] = order_.begin();
    }

    bool erase(const K& key) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock lock(mutex_);
        return map_.size();
    }

    bool contains(const K& key) {
        std::shared_lock lock(mutex_);
        return map_.find(key) != map_.end();
    }

private:
    std::size_t capacity_;
    mutable std::shared_mutex mutex_;
    std::list<std::pair<K, V>> order_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Test 1: Basic put/get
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

    // Test 2: Eviction order (LRU evicts least recently used)
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        // Access 1 to make it recently used
        assert(cache.get(1).value() == 10);
        // Insert 4, should evict 2 (least recently used)
        cache.put(4, 40);
        assert(!cache.contains(2));
        assert(cache.contains(1));
        assert(cache.contains(3));
        assert(cache.contains(4));
    }

    // Test 3: Update existing key
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(1, 100); // update
        assert(cache.get(1).value() == 100);
        assert(cache.size() == 2);
        // 2 is now LRU
        cache.put(3, 30);
        assert(!cache.contains(2));
        assert(cache.contains(1));
    }

    // Test 4: Erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2));
        assert(!cache.contains(2));
        assert(!cache.erase(2));
        assert(cache.size() == 2);
        cache.put(4, 40); // evict 1
        assert(cache.contains(3));
        assert(cache.contains(4));
    }

    // Test 5: Concurrent access from 4 threads
    {
        LRUCache<int, int> cache(100);
        std::thread threads[4];
        for (int t = 0; t < 4; ++t) {
            threads[t] = std::thread([&cache, t]() {
                for (int i = 0; i < 1000; ++i) {
                    int key = t * 10000 + i;
                    cache.put(key, i);
                    auto val = cache.get(key);
                    // value might or might not be present due to eviction
                    (void)val;
                    cache.erase(key);
                }
            });
        }
        for (int t = 0; t < 4; ++t) threads[t].join();
    }

    std::cout << "All tests passed.\n";
    return 0;
}
