#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <sstream>
#include <string>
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
        // We need mutable access for splice, so upgrade
        lock.unlock();
        std::unique_lock<std::shared_mutex> wlock(mutex_);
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
        if (map_.size() >= capacity_) {
            auto& back = items_.back();
            map_.erase(back.first);
            items_.pop_back();
        }
        items_.emplace_front(key, value);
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
    std::unordered_map<K, std::pair<V, typename std::list<std::pair<K,V>>::iterator>> map_;
};

int main() {
    // Test eviction order
    {
        LRUCache<int, std::string> cache(3);
        cache.put(1, "a");
        cache.put(2, "b");
        cache.put(3, "c");
        assert(cache.get(1).value() == "a"); // 1 becomes MRU
        cache.put(4, "d"); // evicts 2 (LRU)
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == "a");
        assert(cache.get(3).value() == "c");
        assert(cache.get(4).value() == "d");
    }

    // Test update existing key
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(1, 100); // update, moves to MRU
        assert(cache.get(1).value() == 100);
        cache.put(3, 30); // evicts 2 (LRU)
        assert(!cache.get(2).has_value());
        assert(cache.size() == 2);
    }

    // Test erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.put(3, 3);
        assert(cache.erase(2));
        assert(!cache.get(2).has_value());
        assert(!cache.erase(99));
        assert(cache.size() == 2);
    }

    // Concurrent access from 4 threads
    {
        LRUCache<int, int> cache(10);
        for (int i = 0; i < 10; ++i) cache.put(i, i);
        std::thread threads[4];
        for (int t = 0; t < 4; ++t) {
            threads[t] = std::thread([&cache, t]() {
                for (int i = 0; i < 500; ++i) {
                    int key = (t * 500 + i) % 20;
                    cache.put(key, key * t);
                    cache.get(key);
                    if (i % 10 == 0) cache.erase(key);
                }
            });
        }
        for (auto& th : threads) th.join();
    }

    std::ostringstream oss;
    oss << "All tests passed.\n";
    std::fputs(oss.str().c_str(), stdout);
    return 0;
}
