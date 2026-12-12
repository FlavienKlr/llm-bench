#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <optional>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        items_.splice(items_.begin(), items_, it->second); // mark as most recently used
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it != map_.end()) { // update existing key, bump to front
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        items_.emplace_front(key, value);
        map_[key] = items_.begin();
        if (map_.size() > capacity_) { // evict least recently used (back)
            auto lru = std::prev(items_.end());
            map_.erase(lru->first);
            items_.pop_back();
        }
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mtx_);
        return map_.size();
    }

private:
    using Item = std::pair<K, V>;
    using Iter = typename std::list<Item>::iterator;
    mutable std::mutex mtx_;
    std::size_t capacity_;
    std::list<Item> items_; // front = most recently used
    std::unordered_map<K, Iter> map_;
};

int main() {
    // Eviction order: least recently used is evicted on overflow.
    {
        LRUCache<int, int> c(2);
        c.put(1, 10);
        c.put(2, 20);
        assert(c.get(1).value() == 10); // refreshing 1 makes 2 the LRU
        c.put(3, 30);                   // evicts key 2
        assert(!c.get(2).has_value());
        assert(c.get(1).value() == 10);
        assert(c.get(3).value() == 30);
        assert(c.size() == 2);
    }
    // Updating an existing key replaces the value without growing.
    {
        LRUCache<int, int> c(3);
        c.put(7, 70);
        c.put(7, 77);
        assert(c.size() == 1);
        assert(c.get(7).value() == 77);
    }
    // Erase semantics.
    {
        LRUCache<int, int> c(3);
        c.put(1, 1);
        c.put(2, 2);
        assert(c.erase(1));
        assert(!c.erase(1));            // second erase fails
        assert(!c.get(1).has_value());
        assert(c.get(2).value() == 2);
        c.put(1, 11);                   // key can be re-inserted
        assert(c.get(1).value() == 11);
    }
    // Concurrent access from 4 threads.
    {
        constexpr std::size_t cap = 50;
        LRUCache<int, int> c(cap);
        std::vector<std::thread> threads;
        for (int t = 0; t < 4; ++t) {
            threads.emplace_back([&c, t] {
                for (int i = 0; i < 10000; ++i) {
                    int key = (t * 1000 + i) % 120;
                    c.put(key, i);
                    c.get(key);
                    if (i % 3 == 0) c.erase(key + 1);
                    assert(c.size() <= cap);
                }
            });
        }
        for (auto& th : threads) th.join();
        assert(c.size() <= cap);
    }
    return 0;
}
