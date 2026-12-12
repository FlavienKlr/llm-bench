#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <cassert>
#include <thread>
#include <string>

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
        return map_.size();
    }

private:
    std::size_t capacity_;
    std::mutex mutex_;
    std::list<std::pair<K, V>> list_; // front = most recently used
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // --- Eviction order ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        // Evict key 1 (LRU)
        cache.get(2);          // 2 becomes MRU
        cache.put(4, 40);      // evicts 1
        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == 20);
        assert(cache.get(3).value() == 30);
        assert(cache.get(4).value() == 40);
    }

    // --- Update existing key ---
    {
        LRUCache<int, std::string> cache(2);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(1, "ONE");   // update, 1 becomes MRU
        assert(cache.get(1).value() == "ONE");
        cache.put(3, "three"); // evicts 2 (LRU)
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == "ONE");
        assert(cache.get(3).value() == "three");
    }

    // --- Erase ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 100);
        cache.put(2, 200);
        assert(cache.erase(1));
        assert(!cache.erase(1));
        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == 200);
        assert(cache.size() == 1);
    }

    // --- Concurrent access from 4 threads ---
    {
        LRUCache<int, int> cache(50);
        // Pre-fill
        for (int i = 0; i < 50; ++i) cache.put(i, i * 10);

        std::thread threads[4];
        for (int t = 0; t < 4; ++t) {
            threads[t] = std::thread([&cache, t]() {
                for (int i = 0; i < 500; ++i) {
                    int key = (t * 17 + i * 3) % 80;
                    cache.put(key, key + t);
                    cache.get(key);
                    if (i % 7 == 0) cache.erase(key);
                }
            });
        }
        for (auto& th : threads) th.join();
        // No crash / data race = pass; just verify size invariant
        assert(cache.size() <= 50);
    }

    return 0;
}
