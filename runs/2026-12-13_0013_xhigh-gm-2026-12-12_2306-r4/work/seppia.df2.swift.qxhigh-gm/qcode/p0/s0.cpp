#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <optional>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Thread-safe LRU cache: front of items_ is most recently used.
template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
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
        items_.emplace_front(key, value);
        map_[key] = items_.begin();
        while (items_.size() > capacity_) {
            map_.erase(items_.back().first);
            items_.pop_back();
        }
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

    std::vector<K> keysMRUtoLRU() const {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<K> keys;
        keys.reserve(items_.size());
        for (const auto& entry : items_) keys.push_back(entry.first);
        return keys;
    }

private:
    using List = std::list<std::pair<K, V>>;
    std::size_t capacity_;
    mutable std::mutex mutex_;
    List items_;
    std::unordered_map<K, typename List::iterator> map_;
};

int main() {
    // Eviction order: least recently used entry is removed on overflow.
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.get(1).value() == 10);
        assert(cache.keysMRUtoLRU() == std::vector<int>{1, 3, 2});
        cache.put(4, 40);  // evicts key 2
        assert(!cache.get(2).has_value());
        assert(cache.keysMRUtoLRU() == std::vector<int>{4, 1, 3});
        assert(cache.size() == 3);
    }
    // Updating an existing key replaces value, refreshes recency, no eviction.
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(1, 11);
        assert(cache.get(1).value() == 11);
        assert(cache.get(2).value() == 20);
        assert(cache.size() == 2);
        assert(cache.keysMRUtoLRU() == std::vector<int>{1, 2});
    }
    // erase removes existing keys and is a no-op for missing keys.
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 1);
        cache.put(2, 2);
        assert(cache.erase(1));
        assert(!cache.get(1).has_value());
        assert(!cache.erase(1));
        cache.put(3, 3);
        cache.put(4, 4);  // evicts 2
        assert(!cache.get(2).has_value());
        assert(cache.get(3).value() == 3);
        assert(cache.get(4).value() == 4);
    }
    // Concurrent access from 4 threads: no crashes, cache stays within capacity.
    {
        constexpr int kKeySpace = 200;
        constexpr int kIters = 20000;
        LRUCache<int, int> cache(64);
        auto worker = [&](int id) {
            for (int i = 0; i < kIters; ++i) {
                int key = (id * 7919 + i * 31) % kKeySpace;
                cache.put(key, i);
                cache.get(key);
                if (i % 50 == 0) cache.erase(key);
                (void)cache.size();
            }
        };
        std::vector<std::thread> threads;
        threads.reserve(4);
        for (int t = 0; t < 4; ++t) threads.emplace_back(worker, t);
        for (auto& th : threads) th.join();
        assert(cache.size() <= 64);
        cache.put(-1, 42);
        assert(cache.get(-1).value() == 42);
    }
    return 0;
}
