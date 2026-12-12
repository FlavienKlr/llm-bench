#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <cassert>
#include <string>
#include <thread>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        items_.splice(items_.begin(), items_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        if (items_.size() >= capacity_) {
            auto& back = items_.back();
            map_.erase(back.first);
            items_.pop_back();
        }
        items_.emplace_front(key, value);
        map_[key] = items_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.size();
    }

private:
    std::size_t capacity_;
    std::list<std::pair<K, V>> items_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
    mutable std::mutex mutex_;
};

int main() {
    // Test basic put/get
    {
        LRUCache<int, std::string> cache(3);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(3, "three");
        assert(cache.get(1).value() == "one");
        assert(cache.get(2).value() == "two");
        assert(cache.get(3).value() == "three");
    }

    // Test eviction order (LRU)
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(3, 300);
        // Access 1 to make it most recently used
        assert(cache.get(1).value() == 100);
        // Insert 4, should evict 2 (least recently used)
        cache.put(4, 400);
        assert(cache.get(1).has_value());
        assert(!cache.get(2).has_value());
        assert(cache.get(3).has_value());
        assert(cache.get(4).has_value());
    }

    // Test eviction on full cache
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30); // evicts 1
        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == 20);
        assert(cache.get(3).value() == 30);
    }

    // Test update of existing key
    {
        LRUCache<int, std::string> cache(3);
        cache.put(1, "a");
        cache.put(2, "b");
        cache.put(1, "updated");
        assert(cache.get(1).value() == "updated");
        assert(cache.size() == 2);
        // After update, 1 is most recent; inserting 3 evicts 2
        cache.put(3, "c");
        assert(cache.get(1).has_value());
        assert(!cache.get(2).has_value());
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
        assert(!cache.erase(99)); // non-existent
        assert(cache.size() == 2);
    }

    // Test concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        constexpr int numThreads = 4;
        constexpr int opsPerThread = 1000;
        std::vector<std::thread> threads;

        for (int t = 0; t < numThreads; ++t) {
            threads.emplace_back([&cache, t]() {
                for (int i = 0; i < opsPerThread; ++i) {
                    int key = (t * opsPerThread + i) % 200;
                    if (i % 4 == 0) {
                        cache.put(key, t * 10000 + i);
                    } else if (i % 4 == 1) {
                        cache.get(key);
                    } else if (i % 4 == 2) {
                        cache.erase(key);
                    } else {
                        cache.size();
                    }
                }
            });
        }

        for (auto& t : threads) t.join();
        // If no crash/UB, concurrency test passes
        assert(cache.size() <= 50);
    }

    return 0;
}
