#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <cassert>
#include <thread>
#include <string>

template <typename K, typename V>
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
            // Update existing key
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        if (list_.size() >= capacity_) {
            // Evict least recently used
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

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return list_.size();
    }

private:
    std::size_t capacity_;
    mutable std::mutex mutex_;
    std::list<std::pair<K, V>> list_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Test 1: Basic put and get
    {
        LRUCache<int, std::string> cache(2);
        cache.put(1, "one");
        cache.put(2, "two");
        assert(cache.get(1).value() == "one");
        assert(cache.get(2).value() == "two");
        assert(!cache.get(3).has_value());
    }

    // Test 2: Eviction order (LRU eviction)
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.get(1);       // 1 is now most recently used
        cache.put(3, 30);   // Evicts 2 (LRU)
        assert(cache.get(1).value() == 10);
        assert(!cache.get(2).has_value());
        assert(cache.get(3).value() == 30);
    }

    // Test 3: Update existing key
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(1, 100);  // Update, does not evict
        assert(cache.get(1).value() == 100);
        assert(cache.get(2).value() == 20);
        assert(cache.size() == 2);
    }

    // Test 4: Update refreshes usage order
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(1, 100);  // 1 becomes most recently used
        cache.put(3, 30);   // Evicts 2
        assert(cache.get(1).value() == 100);
        assert(!cache.get(2).has_value());
        assert(cache.get(3).value() == 30);
    }

    // Test 5: Erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2) == true);
        assert(!cache.get(2).has_value());
        assert(cache.erase(2) == false);
        assert(cache.size() == 2);
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
    }

    // Test 6: Capacity 1 edge case
    {
        LRUCache<int, int> cache(1);
        cache.put(1, 10);
        cache.put(2, 20);  // Evicts 1
        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == 20);
    }

    // Test 7: Concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        std::thread threads[4];
        for (int t = 0; t < 4; ++t) {
            threads[t] = std::thread([&cache, t]() {
                for (int i = 0; i < 1000; ++i) {
                    int key = t * 1000 + i;
                    cache.put(key, key * 2);
                    cache.get(key);
                    cache.erase(key);
                }
            });
        }
        for (auto& th : threads) th.join();
    }

    // Test 8: Concurrent reads don't crash
    {
        LRUCache<int, int> cache(100);
        for (int i = 0; i < 100; ++i) cache.put(i, i);

        std::thread threads[4];
        for (int t = 0; t < 4; ++t) {
            threads[t] = std::thread([&cache]() {
                for (int i = 0; i < 200; ++i) {
                    cache.get(i % 100);
                }
            });
        }
        for (auto& th : threads) th.join();
    }

    return 0;
}
