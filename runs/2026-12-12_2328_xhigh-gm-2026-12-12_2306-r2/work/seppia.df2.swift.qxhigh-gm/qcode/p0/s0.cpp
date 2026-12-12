#include <cassert>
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

    // Returns cached value, or nullopt if key absent. Promotes key to MRU.
    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        list_.splice(list_.begin(), list_, it->second); // move to front (MRU)
        return it->second->second;
    }

    // Inserts or updates key; evicts LRU entries if over capacity.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        if (map_.size() == capacity_ && capacity_ > 0) {
            map_.erase(list_.back().first);
            list_.pop_back();
        }
        list_.emplace_front(key, value);
        map_[key] = list_.begin();
    }

    // Returns true if the key was removed.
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

    // Least-recently-used key (for testing eviction order); "" if empty.
    K lruKey() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return list_.empty() ? K() : list_.back().first;
    }

private:
    std::size_t capacity_;
    mutable std::mutex mutex_;
    std::list<std::pair<K, V>> list_; // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Basic get/put and hit promotion.
    {
        LRUCache<int, int> c(2);
        c.put(1, 100);
        c.put(2, 200);
        assert(c.get(1).value() == 100);
        assert(!c.get(3).has_value());
        assert(c.size() == 2);
    }

    // Update of existing key does not grow size and refreshes value.
    {
        LRUCache<int, int> c(2);
        c.put(1, 10);
        c.put(2, 20);
        c.put(1, 11); // update
        assert(c.size() == 2);
        assert(c.get(1).value() == 11);
        c.put(3, 30); // evicts key 2 (LRU after 1 was refreshed)
        assert(!c.get(2).has_value());
        assert(c.get(1).value() == 11);
        assert(c.get(3).value() == 30);
    }

    // Eviction order: least recently used key is evicted first.
    {
        LRUCache<int, int> c(2);
        c.put(1, 1);
        c.put(2, 2);
        assert(c.lruKey() == 2);
        c.get(1);           // 1 becomes MRU, 2 is now LRU
        assert(c.lruKey() == 2);
        c.put(3, 3);        // evicts 2
        assert(c.lruKey() == 1);
        assert(!c.get(2).has_value());
        assert(c.get(1).value() == 1);
        assert(c.get(3).value() == 3);
    }

    // Erase: existing key removed, missing key reports false, space freed.
    {
        LRUCache<int, int> c(2);
        c.put(1, 1);
        c.put(2, 2);
        assert(c.erase(1) == true);
        assert(c.erase(1) == false);
        assert(!c.get(1).has_value());
        c.put(3, 3); // capacity available now; key 2 must survive
        assert(c.get(2).value() == 2);
        assert(c.size() == 2);
    }

    // Concurrent access from 4 threads.
    {
        LRUCache<int, int> c(16);
        std::vector<std::thread> threads;
        for (int t = 0; t < 4; ++t) {
            threads.emplace_back([&c, t] {
                for (int i = 0; i < 1000; ++i) {
                    int key = t * 100 + (i % 50);
                    c.put(key, i);
                    (void)c.get(key);
                    c.get(key + 1);       // may or may not exist
                    if (i % 10 == 0) c.erase(key);
                }
            });
        }
        for (auto& th : threads) th.join();
        assert(c.size() <= 16);
        for (int t = 0; t < 4; ++t) {
            int key = t * 100 + 49; // last inserted before possible erase cycles
            auto v = c.get(key);
            assert(!v.has_value() || *v >= 0);
        }
    }

    // Capacity of 1 degenerates to a single-entry cache.
    {
        LRUCache<int, int> c(1);
        c.put(7, 7);
        c.put(8, 8);
        assert(!c.get(7).has_value());
        assert(c.get(8).value() == 8);
    }

    return 0;
}
