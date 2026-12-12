#include <list>
#include <unordered_map>
#include <optional>
#include <shared_mutex>
#include <cassert>
#include <thread>
#include <string>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t cap) : capacity_(cap) {}

    std::optional<V> get(const K& key) {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Need to move to front, so upgrade to unique lock
        lock.unlock();
        std::unique_lock<std::shared_mutex> ulock(mutex_);
        items_.splice(items_.begin(), items_, it->second.second);
        return it->second.first;
    }

    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second.first = value;
            items_.splice(items_.begin(), items_, it->second.second);
            return;
        }
        if (items_.size() == capacity_) {
            auto last = std::prev(items_.end());
            map_.erase(last->first);
            items_.pop_back();
        }
        items_.push_front({key, value});
        map_[key] = {value, items_.begin()};
    }

    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second.second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return map_.size();
    }

private:
    std::size_t capacity_;
    mutable std::shared_mutex mutex_;
    std::list<std::pair<K, V>> items_; // front = MRU
    std::unordered_map<K, std::pair<V, typename std::list<std::pair<K, V>>::iterator>> map_;
};

int main() {
    // Test basic put/get
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.get(1).value() == 10);
        assert(cache.get(2).value() == 20);
        assert(cache.get(3).value() == 30);
    }

    // Test eviction order (LRU eviction)
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        cache.get(1);        // 1 becomes MRU: order 1,2,3 -> 3 is LRU
        cache.put(4, 40);    // evicts 3 (LRU)
        assert(!cache.get(3).has_value());
        assert(cache.get(1).value() == 10);
        assert(cache.get(2).value() == 20);
        assert(cache.get(4).value() == 40);
    }

    // Test update of existing key
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(1, 100);   // update
        assert(cache.get(1).value() == 100);
        assert(cache.get(2).value() == 20);
        cache.put(3, 30);   // evicts 2 (LRU since 1 was just updated)
        assert(!cache.get(2).has_value());
    }

    // Test erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        assert(cache.erase(1));
        assert(!cache.get(1).has_value());
        assert(!cache.erase(99));
        assert(cache.size() == 1);
    }

    // Test size
    {
        LRUCache<int, int> cache(5);
        assert(cache.size() == 0);
        cache.put(1, 1);
        cache.put(2, 2);
        assert(cache.size() == 2);
    }

    // Test get on missing key
    {
        LRUCache<int, std::string> cache(2);
        assert(!cache.get(42).has_value());
    }

    // Concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        constexpr int numThreads = 4;
        constexpr int opsPerThread = 5000;

        std::thread threads[numThreads];
        for (int t = 0; t < numThreads; ++t) {
            threads[t] = std::thread([&cache, t]() {
                for (int i = 0; i < opsPerThread; ++i) {
                    int key = (t * 1000 + i) % 200;
                    if (i % 3 == 0) {
                        cache.put(key, t * 10000 + i);
                    } else if (i % 3 == 1) {
                        cache.get(key);
                    } else {
                        cache.erase(key);
                    }
                }
            });
        }
        for (auto& th : threads) th.join();
        // Just verify no crash and size is within bounds
        assert(cache.size() <= 50);
    }

    return 0;
}
