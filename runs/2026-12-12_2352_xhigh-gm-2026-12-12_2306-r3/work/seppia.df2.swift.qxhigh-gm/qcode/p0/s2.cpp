#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename K, typename V>
class LruCache {
public:
    explicit LruCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lk(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        items_.splice(items_.begin(), items_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lk(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        if (items_.size() == capacity_) {
            map_.erase(items_.back().first);
            items_.pop_back();
        }
        items_.emplace_front(key, value);
        map_[key] = items_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lk(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lk(mutex_);
        return items_.size();
    }

private:
    std::size_t capacity_;
    mutable std::mutex mutex_;
    std::list<std::pair<K, V>> items_;  // front = most recently used
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Eviction order: oldest/least-recently-used entry is evicted.
    {
        LruCache<int, int> cache(2);
        cache.put(1, 100);
        cache.put(2, 200);
        assert(cache.size() == 2);
        assert(cache.get(1).value() == 100); // 1 becomes MRU
        cache.put(3, 300);                   // evicts key 2
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 100);
        assert(cache.get(3).value() == 300);
        assert(cache.size() == 2);
    }

    // Updating an existing key replaces the value and refreshes recency.
    {
        LruCache<int, int> cache(2);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.put(1, 11); // update, no growth
        assert(cache.get(1).value() == 11);
        assert(cache.size() == 2);
        cache.put(3, 3);  // evicts key 2, not 1
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 11);
    }

    // Eviction with capacity 1.
    {
        LruCache<int, int> cache(1);
        cache.put(7, 70);
        cache.put(8, 80);
        assert(!cache.get(7).has_value());
        assert(cache.get(8).value() == 80);
        assert(cache.size() == 1);
    }

    // Erase: present key removed, missing key reports false.
    {
        LruCache<int, int> cache(3);
        cache.put(1, 1);
        cache.put(2, 2);
        assert(cache.erase(1));
        assert(!cache.erase(1));
        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == 2);
        assert(cache.size() == 1);
    }

    // Concurrent access from 4 threads must stay race-free and bounded.
    {
        LruCache<int, int> cache(50);
        auto worker = [&](int tid) {
            for (int i = 0; i < 2000; ++i) {
                int key = (tid * 7919 + i * 31) % 300;
                cache.put(key, key * (tid + 1));
                cache.get(key);
                if (i % 10 == 0) cache.erase(key);
            }
        };
        std::vector<std::thread> ts;
        for (int t = 0; t < 4; ++t) ts.emplace_back(worker, t);
        for (auto& t : ts) t.join();
        assert(cache.size() <= 50);
    }

    return 0;
}
