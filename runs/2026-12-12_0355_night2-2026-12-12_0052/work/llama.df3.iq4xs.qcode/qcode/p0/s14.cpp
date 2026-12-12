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
        // Upgrade to unique lock for moving the list node
        lock.unlock();
        std::unique_lock<std::shared_mutex> ulock(mutex_);
        // Re-check after upgrade (another thread may have erased)
        it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        list_.splice(list_.begin(), list_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        if (list_.size() >= capacity_) {
            auto& back = list_.back();
            map_.erase(back.first);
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

    std::size_t capacity() const { return capacity_; }

private:
    std::size_t capacity_;
    mutable std::shared_mutex mutex_;
    std::list<std::pair<K, V>> list_;  // front = most recently used
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // --- Basic put and get ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(3, 300);
        assert(cache.get(1).value() == 100);
        assert(cache.get(2).value() == 200);
        assert(cache.get(3).value() == 300);
        assert(cache.size() == 3);
    }

    // --- Eviction order ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        // Access key 1 to make it recently used
        cache.get(1);
        // Insert 4 -> evicts key 2 (least recently used)
        cache.put(4, 40);
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
        assert(cache.get(4).value() == 40);
        assert(cache.size() == 3);
    }

    // --- Update existing key ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(1, 99);  // update
        assert(cache.get(1).value() == 99);
        assert(cache.size() == 2);
    }

    // --- Erase ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2) == true);
        assert(cache.erase(2) == false);  // already erased
        assert(!cache.get(2).has_value());
        assert(cache.size() == 2);
        // After erase, key 1 and 3 still accessible
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
    }

    // --- Eviction after erase frees room ---
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.erase(1);
        cache.put(3, 30);  // should not evict since we have room
        cache.put(4, 40);  // should evict key 2
        assert(!cache.get(1).has_value());
        assert(!cache.get(2).has_value());
        assert(cache.get(3).value() == 30);
        assert(cache.get(4).value() == 40);
    }

    // --- Concurrent access from 4 threads ---
    {
        LRUCache<int, int> cache(100);
        constexpr int numThreads = 4;
        constexpr int numOps = 1000;

        std::thread threads[numThreads];
        for (int t = 0; t < numThreads; ++t) {
            threads[t] = std::thread([&cache, t]() {
                for (int i = 0; i < numOps; ++i) {
                    int key = t * numOps + i;
                    cache.put(key, key * 2);
                    auto val = cache.get(key);
                    if (val.has_value()) {
                        assert(val.value() == key * 2);
                    }
                    if (i % 10 == 0) {
                        cache.erase(key - 1);
                    }
                }
            });
        }
        for (int t = 0; t < numThreads; ++t) {
            threads[t].join();
        }
        // Sanity: size should be <= capacity
        assert(cache.size() <= cache.capacity());
    }

    // --- Capacity 1 ---
    {
        LRUCache<int, int> cache(1);
        cache.put(1, 10);
        assert(cache.get(1).value() == 10);
        cache.put(2, 20);  // evicts 1
        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == 20);
    }

    return 0;
}
