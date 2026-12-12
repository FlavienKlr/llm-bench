#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <thread>
#include <unordered_map>

template <typename K, typename V>
class LRUCache {
    std::shared_mutex mtx_;
    size_t cap_;
    std::list<K> order_; // front = most recent, back = LRU
    std::unordered_map<K, std::pair<V, decltype(order_.begin())>> map_;

public:
    explicit LRUCache(size_t cap) : cap_(cap) { assert(cap > 0); }

    std::optional<V> get(const K& key) {
        std::unique_lock lock(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        order_.erase(it->second.second);
        order_.push_front(key);
        it->second.second = order_.begin();
        return it->second.first;
    }

    void put(const K& key, const V& value) {
        std::unique_lock lock(mtx_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            order_.erase(it->second.second);
            it->second.first = value;
            it->second.second = order_.begin();
            order_.push_front(key);
            order_.erase(std::next(order_.begin()));
            return;
        }
        if (map_.size() >= cap_) {
            map_.erase(order_.back());
            order_.pop_back();
        }
        order_.push_front(key);
        map_[key] = {value, order_.begin()};
    }

    bool erase(const K& key) {
        std::unique_lock lock(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second.second);
        map_.erase(it);
        return true;
    }

    size_t size() const {
        std::shared_lock lock(mtx_);
        return map_.size();
    }
};

// Fix: put for existing key needs correct iterator handling
// Let me rewrite the class properly

template <typename K, typename V>
class LRUCacheFinal {
    mutable std::shared_mutex mtx_;
    size_t cap_;
    std::list<K> order_;
    struct Entry { V val; typename std::list<K>::iterator it; };
    std::unordered_map<K, Entry> map_;

public:
    explicit LRUCacheFinal(size_t cap) : cap_(cap) { assert(cap > 0); }

    std::optional<V> get(const K& key) {
        std::unique_lock lock(mtx_);
        auto mit = map_.find(key);
        if (mit == map_.end()) return std::nullopt;
        order_.erase(mit->second.it);
        order_.push_front(key);
        mit->second.it = order_.begin();
        return mit->second.val;
    }

    void put(const K& key, const V& value) {
        std::unique_lock lock(mtx_);
        auto mit = map_.find(key);
        if (mit != map_.end()) {
            mit->second.val = value;
            order_.erase(mit->second.it);
            order_.push_front(key);
            mit->second.it = order_.begin();
            return;
        }
        if (map_.size() >= cap_) {
            map_.erase(order_.back());
            order_.pop_back();
        }
        order_.push_front(key);
        map_[key] = {value, order_.begin()};
    }

    bool erase(const K& key) {
        std::unique_lock lock(mtx_);
        auto mit = map_.find(key);
        if (mit == map_.end()) return false;
        order_.erase(mit->second.it);
        map_.erase(mit);
        return true;
    }

    size_t size() const {
        std::shared_lock lock(mtx_);
        return map_.size();
    }
};

int main() {
    // Test eviction order
    {
        LRUCacheFinal<int,int> c(3);
        c.put(1,100); c.put(2,200); c.put(3,300);
        assert(c.get(1).value() == 100); // 2,3,1 -> 1 is now MRU
        c.put(4,400); // evicts 2 (LRU)
        assert(!c.get(2).has_value());
        assert(c.get(1).value() == 100);
        assert(c.get(3).value() == 300);
        assert(c.get(4).value() == 400);
    }

    // Test update existing key
    {
        LRUCacheFinal<int,int> c(2);
        c.put(1,10); c.put(2,20);
        c.put(1,99); // update, makes 1 MRU
        assert(c.get(1).value() == 99);
        c.put(3,30); // evicts 2 (LRU)
        assert(!c.get(2).has_value());
        assert(c.get(1).value() == 99);
    }

    // Test erase
    {
        LRUCacheFinal<int,int> c(3);
        c.put(1,10); c.put(2,20); c.put(3,30);
        assert(c.erase(2));
        assert(!c.get(2).has_value());
        assert(!c.erase(2)); // double erase
        assert(c.size() == 2);
        assert(c.get(1).value() == 10);
        assert(c.get(3).value() == 30);
    }

    // Concurrent access
    {
        LRUCacheFinal<int,int> c(50);
        for (int i = 0; i < 50; ++i) c.put(i, i * 10);
        std::thread threads[4];
        for (int t = 0; t < 4; ++t) {
            threads[t] = std::thread([&c, t]() {
                for (int i = 0; i < 200; ++i) {
                    int key = (t * 200 + i) % 80;
                    if (i % 3 == 0) c.put(key, i);
                    else if (i % 3 == 1) c.get(key);
                    else c.erase(key);
                }
            });
        }
        for (auto& th : threads) th.join();
        assert(c.size() <= 50);
    }

    // Verify no data corruption after concurrent ops
    {
        LRUCacheFinal<int,int> c(10);
        std::thread threads[4];
        for (int t = 0; t < 4; ++t) {
            threads[t] = std::thread([&c]() {
                for (int i = 0; i < 500; ++i)
                    c.put(i % 20, i);
            });
        }
        for (auto& th : threads) th.join();
        assert(c.size() <= 10);
        // All entries in cache should have consistent keys
        for (int i = 0; i < 10; ++i) {
            auto v = c.get(i % 20);
            // just ensure no crash
            (void)v;
        }
    }

    return 0;
}
