#include <cassert>
#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <thread>

template <typename K, typename V>
class LRUCache {
    std::size_t cap_;
    std::list<std::pair<K, V>> order_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
    mutable std::mutex mtx_;

public:
    explicit LRUCache(std::size_t cap) : cap_(cap) { assert(cap > 0); }

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lk(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& val) {
        std::lock_guard<std::mutex> lk(mtx_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = val;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (map_.size() >= cap_) {
            map_.erase(order_.back().first);
            order_.pop_back();
        }
        order_.emplace_front(key, val);
        map_[key] = order_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lk(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lk(mtx_);
        return map_.size();
    }
};

int main() {
    // --- Eviction order ---
    {
        LRUCache<int, int> c(3);
        c.put(1, 10); c.put(2, 20); c.put(3, 30);
        // order: 3,2,1 -> evict 1 next
        assert(c.get(2).value() == 20); // access 2 -> order: 2,3,1
        c.put(4, 40);                   // evict 1
        assert(!c.get(1).has_value());
        assert(c.get(2).value() == 20);
        assert(c.get(3).value() == 30);
        assert(c.get(4).value() == 40);
        assert(c.size() == 3);
    }

    // --- Update existing key ---
    {
        LRUCache<int, int> c(2);
        c.put(1, 10);
        c.put(2, 20);
        c.put(1, 99); // update, moves to front
        assert(c.get(1).value() == 99);
        c.put(3, 30); // evict 2 (least recently used)
        assert(!c.get(2).has_value());
        assert(c.get(1).value() == 99);
        assert(c.get(3).value() == 30);
    }

    // --- Erase ---
    {
        LRUCache<int, int> c(3);
        c.put(1, 1); c.put(2, 2); c.put(3, 3);
        assert(c.erase(2));
        assert(!c.get(2).has_value());
        assert(!c.erase(2));
        assert(c.size() == 2);
    }

    // --- Capacity 1 ---
    {
        LRUCache<int, int> c(1);
        c.put(1, 1);
        c.put(2, 2);
        assert(!c.get(1).has_value());
        assert(c.get(2).value() == 2);
    }

    // --- Concurrent access (4 threads) ---
    {
        LRUCache<int, int> cache(50);
        constexpr int ITER = 5000;
        std::thread workers[4];
        for (int t = 0; t < 4; ++t) {
            workers[t] = std::thread([&cache, t]() {
                for (int i = 0; i < ITER; ++i) {
                    int key = (t * 100 + i) % 200;
                    cache.put(key, key * 10);
                    cache.get(key);
                    if (i % 5 == 0) cache.erase(key);
                }
            });
        }
        for (auto& th : workers) th.join();
        // Just ensure no crash / deadlock
        assert(cache.size() <= 50);
    }

    return 0;
}
