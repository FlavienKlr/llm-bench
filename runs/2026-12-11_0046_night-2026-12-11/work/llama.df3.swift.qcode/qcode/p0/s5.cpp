#include <cassert>
#include <list>
#include <unordered_map>
#include <optional>
#include <shared_mutex>
#include <variant>
#include <string>
#include <thread>

template<typename K, typename V>
class LRUCache {
    std::size_t capacity_;
    mutable std::shared_mutex mtx_;
    std::list<K> order_; // front = MRU, back = LRU
    std::unordered_map<K, std::pair<V, std::list<K>::iterator>> map_;
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    void get(const K& key) {
        std::unique_lock lock(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return;
        order_.splice(order_.begin(), order_, it->second.second);
    }
    std::optional<V> getVal(const K& key) {
        std::unique_lock lock(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second.second);
        return it->second.first;
    }
    void put(const K& key, const V& val) {
        std::unique_lock lock(mtx_);
        if (map_.count(key)) {
            map_[key].first = val;
            order_.splice(order_.begin(), order_, map_[key].second);
            return;
        }
        if (map_.size() >= capacity_) {
            map_.erase(order_.back());
            order_.pop_back();
        }
        order_.push_front(key);
        map_[key] = {val, order_.begin()};
    }
    bool erase(const K& key) {
        std::unique_lock lock(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second.second);
        map_.erase(it);
        return true;
    }
    std::size_t size() const {
        std::shared_lock lock(mtx_);
        return map_.size();
    }
};

using Cache = LRUCache<int, std::string>;

int main() {
    // Test eviction order
    {
        Cache c(3);
        c.put(1, "one"); c.put(2, "two"); c.put(3, "three");
        assert(c.getVal(1).value() == "one"); // 1 is now MRU, 2 is LRU
        c.put(4, "four"); // evicts 2
        assert(!c.getVal(2).has_value());
        assert(c.getVal(1).value() == "one");
        assert(c.getVal(3).value() == "three");
        assert(c.getVal(4).value() == "four");
    }
    // Test update existing key
    {
        Cache c(2);
        c.put(1, "a"); c.put(2, "b");
        c.put(1, "z"); // update 1
        assert(c.getVal(1).value() == "z");
        c.put(3, "c"); // evicts 2 (LRU)
        assert(!c.getVal(2).has_value());
        assert(c.getVal(1).value() == "z");
    }
    // Test erase
    {
        Cache c(3);
        c.put(1, "x"); c.put(2, "y"); c.put(3, "z");
        assert(c.erase(2));
        assert(!c.getVal(2).has_value());
        assert(!c.erase(99));
        assert(c.size() == 2);
    }
    // Concurrent access from 4 threads
    {
        Cache c(50);
        std::thread threads[4];
        for (int t = 0; t < 4; t++) {
            threads[t] = std::thread([&c, t]() {
                for (int i = 0; i < 200; i++) {
                    int key = (t * 200 + i) % 80;
                    c.put(key, std::to_string(i));
                    c.getVal(key);
                    if (i % 10 == 0) c.erase(key);
                }
            });
        }
        for (auto& th : threads) th.join();
    }
    return 0;
}
