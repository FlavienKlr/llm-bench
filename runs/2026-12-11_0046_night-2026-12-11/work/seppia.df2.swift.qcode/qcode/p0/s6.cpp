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
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        items_.splice(items_.begin(), items_, it->second.second);
        return it->second.first;
    }

    void put(const K& key, const V& value) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing value and move to front
            it->second.first = value;
            items_.splice(items_.begin(), items_, it->second.second);
            return;
        }
        if (items_.size() >= capacity_) {
            // Evict least recently used (back of list)
            auto& back = items_.back();
            map_.erase(back.first);
            items_.pop_back();
        }
        items_.push_front({key, value});
        map_[key] = {value, items_.begin()};
    }

    bool erase(const K& key) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second.second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock lock(mutex_);
        return map_.size();
    }

private:
    using ListIter = typename std::list<std::pair<K, V>>::iterator;
    std::size_t capacity_;
    mutable std::shared_mutex mutex_;
    std::list<std::pair<K, V>> items_;
    std::unordered_map<K, std::pair<V, ListIter>> map_;
};

int main() {
    // Test basic get/put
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

    // Test eviction order (LRU)
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(3, 300);
        // Access 1 to make it recently used; order: 2=LRU, 1, 3
        cache.get(1);
        cache.put(4, 400); // Evicts 2
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 100);
        assert(cache.get(3).value() == 300);
        assert(cache.get(4).value() == 400);
    }

    // Test update existing key
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(1, 99); // Update, does not evict
        assert(cache.size() == 2);
        assert(cache.get(1).value() == 99);
        assert(cache.get(2).value() == 20);
    }

    // Test erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.put(3, 3);
        assert(cache.erase(2) == true);
        assert(!cache.get(2).has_value());
        assert(cache.erase(99) == false);
        assert(cache.size() == 2);
    }

    // Test concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        std::thread threads[4];
        for (int t = 0; t < 4; ++t) {
            threads[t] = std::thread([&cache, t]() {
                for (int i = 0; i < 200; ++i) {
                    int key = t * 1000 + i;
                    cache.put(key, key * 2);
                    cache.get(key);
                    if (i % 10 == 0) cache.erase(key);
                }
            });
        }
        for (auto& th : threads) th.join();
        // Cache should still be valid and within capacity
        assert(cache.size() <= 50);
    }

    // Capacity=1 eviction
    {
        LRUCache<int, int> cache(1);
        cache.put(1, 1);
        cache.put(2, 2); // Evicts 1
        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == 2);
    }

    return 0;
}
