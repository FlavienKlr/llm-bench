#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <thread>
#include <unordered_map>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        list_.splice(list_.begin(), list_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        if (list_.size() >= capacity_) {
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

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return list_.size();
    }

    bool contains(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.find(key) != map_.end();
    }

private:
    std::size_t capacity_;
    std::mutex mutable mutex_;
    std::list<std::pair<K, V>> list_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Test basic put and get
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(3, 300);
        assert(cache.get(1).value() == 100);
        assert(cache.get(2).value() == 200);
        assert(cache.get(3).value() == 300);
        assert(!cache.get(4).has_value());
    }

    // Test eviction order (LRU eviction)
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(3, 300);
        // Access key 1 to make it recently used
        cache.get(1);
        // Insert 4, should evict key 2 (least recently used)
        cache.put(4, 400);
        assert(!cache.contains(2));
        assert(cache.get(1).value() == 100);
        assert(cache.get(3).value() == 300);
        assert(cache.get(4).value() == 400);
    }

    // Test eviction with repeated access patterns
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.get(1);       // 1 is now MRU
        cache.put(3, 30);   // evicts 2
        assert(!cache.contains(2));
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
    }

    // Test update of existing key
    {
        LRUCache<int, std::string> cache(3);
        cache.put(1, "alice");
        cache.put(2, "bob");
        cache.put(1, "updated_alice");  // update existing
        assert(cache.get(1).value() == "updated_alice");
        assert(cache.size() == 2);
        // Updating should refresh recency
        cache.put(3, "charlie");
        cache.get(2);       // 2 is MRU now
        cache.put(4, "dave"); // evicts 3 (LRU), since 1 was accessed before 2
        // After get(1) via update, 1 is MRU; then get(2) is MRU
        // LRU is 3, so inserting 4 evicts 3
        assert(!cache.contains(3));
        assert(cache.get(1).value() == "updated_alice");
        assert(cache.get(2).value() == "bob");
    }

    // Test erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(3, 300);
        assert(cache.erase(2));
        assert(!cache.contains(2));
        assert(cache.size() == 2);
        assert(!cache.erase(2));  // already erased
        assert(cache.get(1).value() == 100);
        assert(cache.get(3).value() == 300);
        // After erase, space is available
        cache.put(4, 400);
        cache.put(5, 500);
        assert(cache.size() == 3);
    }

    // Test capacity=1
    {
        LRUCache<int, int> cache(1);
        cache.put(1, 10);
        assert(cache.get(1).value() == 10);
        cache.put(2, 20);
        assert(!cache.contains(1));
        assert(cache.get(2).value() == 20);
    }

    // Test concurrent access from 4 threads
    {
        LRUCache<int, int> cache(100);
        constexpr int num_threads = 4;
        constexpr int ops_per_thread = 10000;

        std::thread threads[num_threads];
        for (int t = 0; t < num_threads; ++t) {
            threads[t] = std::thread([&cache, t]() {
                for (int i = 0; i < ops_per_thread; ++i) {
                    int key = (t * ops_per_thread + i) % 200;
                    if (i % 4 == 0) {
                        cache.get(key);
                    } else if (i % 4 == 1) {
                        cache.put(key, i);
                    } else if (i % 4 == 2) {
                        cache.erase(key);
                    } else {
                        cache.put(key, i * 2);
                    }
                }
            });
        }
        for (int t = 0; t < num_threads; ++t) {
            threads[t].join();
        }
        // Cache should still be in a valid state with size <= capacity
        assert(cache.size() <= 100);
    }

    return 0;
}
