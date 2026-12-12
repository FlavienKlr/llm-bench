#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <thread>
#include <unordered_map>
#include <vector>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {
        assert(capacity > 0);
    }

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        items_.splice(items_.begin(), items_, it->second.second);
        return it->second.first;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second.first = value;
            items_.splice(items_.begin(), items_, it->second.second);
            return;
        }
        if (items_.size() == capacity_) {
            map_.erase(items_.back().first);
            items_.pop_back();
        }
        items_.push_front(key);
        map_[key] = {value, items_.begin()};
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second.second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.size();
    }

private:
    std::size_t capacity_;
    mutable std::mutex mutex_;
    std::list<K> items_;
    std::unordered_map<K, std::pair<V, typename std::list<K>::iterator>> map_;
};

int main() {
    // Eviction order: least recently used key is evicted first.
    {
        LRUCache<int, std::string> cache(3);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(3, "three");
        cache.get(1);            // 1 becomes most recently used
        cache.put(4, "four");    // evicts 2 (LRU)
        assert(!cache.get(2).has_value());
        assert(cache.get(1) == "one");
        assert(cache.get(3) == "three");
        assert(cache.get(4) == "four");
        assert(cache.size() == 3);
    }

    // Updating an existing key replaces value and refreshes recency.
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(1, 11);        // update, 1 now MRU
        cache.put(3, 30);        // evicts 2
        assert(cache.get(1) == 11);
        assert(!cache.get(2).has_value());
        assert(cache.size() == 2);
    }

    // Erase removes a key and is idempotent.
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 100);
        cache.put(2, 200);
        assert(cache.erase(1));
        assert(!cache.get(1).has_value());
        assert(!cache.erase(1));
        assert(cache.get(2) == 200);
        assert(cache.size() == 1);
    }

    // Concurrent access from 4 threads; keys per thread are disjoint
    // from eviction pressure on other threads' keys.
    {
        LRUCache<int, int> cache(64);
        constexpr int threads = 4;
        constexpr int ops = 5000;
        std::vector<std::thread> pool;
        pool.reserve(threads);
        for (int t = 0; t < threads; ++t) {
            pool.emplace_back([&cache, t] {
                for (int i = 0; i < ops; ++i) {
                    int key = t * 100000 + i % 100;
                    cache.put(key, i);
                    auto v = cache.get(key);
                    (void)v;
                    if (i % 10 == 9) cache.erase(key);
                }
            });
        }
        for (auto& th : pool) th.join();
        assert(cache.size() <= 64);
    }

    return 0;
}
