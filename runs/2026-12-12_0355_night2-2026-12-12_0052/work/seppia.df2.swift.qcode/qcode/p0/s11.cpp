#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <thread>
#include <unordered_map>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // We need to move to front, so upgrade to unique.
        // shared_mutex doesn't support upgrade atomically, so we use a full lock here
        // and handle via a separate mutable list approach.
        // For simplicity, use unique_lock:
        lock.unlock();
        std::unique_lock<std::shared_mutex> wlock(mutex_);
        it = map_.find(key); // re-find after upgrade
        if (it == map_.end()) return std::nullopt;
        list_.splice(list_.begin(), list_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        if (list_.size() >= capacity_) {
            auto last = std::prev(list_.end());
            map_.erase(last->first);
            list_.pop_back();
        }
        list_.emplace_front(key, value);
        map_[key] = list_.begin();
    }

    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return list_.size();
    }

private:
    std::size_t capacity_;
    mutable std::shared_mutex mutex_;
    std::list<std::pair<K, V>> list_; // front = most recent
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Test basic put/get
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(3, 300);
        assert(cache.get(1).value() == 100);
        assert(cache.get(2).value() == 200);
        assert(cache.get(3).value() == 300);
    }

    // Test eviction order (least recently used evicted first)
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        // Access 1 to make it recently used, so 2 becomes LRU
        cache.get(1);
        cache.put(4, 40); // should evict 2
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
        assert(cache.get(4).value() == 40);
    }

    // Test update of existing key
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(1, 99); // update, not insert
        assert(cache.size() == 2);
        assert(cache.get(1).value() == 99);
        assert(cache.get(2).value() == 20);
    }

    // Test erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2));
        assert(cache.size() == 2);
        assert(!cache.get(2).has_value());
        assert(!cache.erase(2)); // erase non-existent
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
    }

    // Test eviction cascade
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.put(3, 3); // evicts 1
        assert(!cache.get(1).has_value());
        cache.put(4, 4); // evicts 2
        assert(!cache.get(2).has_value());
        assert(cache.get(3).value() == 3);
        assert(cache.get(4).value() == 4);
    }

    // Test concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        // Pre-populate
        for (int i = 0; i < 50; ++i) cache.put(i, i * 10);

        std::thread workers[4];
        for (int t = 0; t < 4; ++t) {
            workers[t] = std::thread([&cache, t]() {
                for (int i = 0; i < 200; ++i) {
                    int key = (t * 200 + i) % 100;
                    cache.put(key, key + t);
                    cache.get(key);
                    if (i % 10 == 0) cache.erase(key);
                }
            });
        }
        for (int t = 0; t < 4; ++t) workers[t].join();
    }

    // Test capacity 1
    {
        LRUCache<int, int> cache(1);
        cache.put(1, 1);
        assert(cache.get(1).value() == 1);
        cache.put(2, 2); // evicts 1
        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == 2);
    }

    // Test get non-existent key
    {
        LRUCache<int, int> cache(5);
        assert(!cache.get(42).has_value());
    }

    return 0;
}
