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
        return it->second.value;
    }

    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second.value = value;
            list_.erase(it->second.listIt);
            list_.push_front({key, value});
            it->second.listIt = list_.begin();
            return;
        }
        if (list_.size() >= capacity_) {
            auto last = list_.back();
            map_.erase(last.key);
            list_.pop_back();
        }
        list_.push_front({key, value});
        map_[key] = {list_.begin(), value};
    }

    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second.listIt);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return map_.size();
    }

private:
    struct Entry {
        typename std::list<std::pair<K, V>>::iterator listIt;
        V value;
    };
    std::size_t capacity_;
    mutable std::shared_mutex mutex_;
    std::list<std::pair<K, V>> list_; // front = MRU
    std::unordered_map<K, Entry> map_;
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

    // Test eviction order
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        cache.get(1);       // 1 is now MRU, 2 is LRU
        cache.put(4, 40);   // evicts 2 (LRU)
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
        assert(cache.get(4).value() == 40);
    }

    // Test update existing key
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(1, 100);  // update, becomes MRU
        assert(cache.get(1).value() == 100);
        cache.put(3, 30);
        cache.put(4, 40);   // evicts 2 (LRU now)
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 100);
    }

    // Test erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2));
        assert(!cache.get(2).has_value());
        assert(cache.size() == 2);
        assert(!cache.erase(2)); // already erased
        // After erase, eviction should remove 1 next
        cache.put(4, 40);
        cache.get(3);
        cache.put(5, 50); // evicts 1 (LRU)
        assert(!cache.get(1).has_value());
    }

    // Test concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        std::thread threads[4];
        for (int t = 0; t < 4; ++t) {
            threads[t] = std::thread([&cache, t]() {
                for (int i = 0; i < 1000; ++i) {
                    int key = t * 1000 + i;
                    cache.put(key, key * 2);
                    cache.get(key);
                    if (i % 3 == 0) cache.erase(key);
                }
            });
        }
        for (auto& th : threads) th.join();
        // Cache should still be valid and within capacity
        assert(cache.size() <= 50);
    }

    // Test capacity of 1
    {
        LRUCache<int, int> cache(1);
        cache.put(1, 1);
        cache.put(2, 2);
        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == 2);
    }

    return 0;
}
