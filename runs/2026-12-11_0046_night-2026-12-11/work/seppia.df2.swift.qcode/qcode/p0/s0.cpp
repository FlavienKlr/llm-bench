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
    explicit LRUCache(std::size_t capacity) : cap_(capacity) {
        if (cap_ == 0) throw std::invalid_argument("capacity must be > 0");
    }

    std::optional<V> get(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second.second);
        return it->second.first;
    }

    void put(const K& key, const V& value) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second.first = value;
            order_.splice(order_.begin(), order_, it->second.second);
            return;
        }
        if (map_.size() >= cap_) {
            auto& back = order_.back();
            map_.erase(back.first);
            order_.pop_back();
        }
        order_.emplace_front(key, value);
        map_[key] = {value, order_.begin()};
    }

    bool erase(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second.second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock lock(mu_);
        return map_.size();
    }

private:
    std::size_t cap_;
    mutable std::shared_mutex mu_;
    std::list<std::pair<K, V>> order_;
    std::unordered_map<K, std::pair<V, typename std::list<std::pair<K,V>>::iterator>> map_;
};

int main() {
    // Eviction order
    {
        LRUCache<int, std::string> c(3);
        c.put(1, "a"); c.put(2, "b"); c.put(3, "c");
        c.get(1);
        c.put(4, "d"); // evicts 2
        assert(!c.get(2).has_value());
        assert(c.get(1).value() == "a");
        assert(c.get(3).value() == "c");
        assert(c.get(4).value() == "d");
    }
    // Update existing key
    {
        LRUCache<int, int> c(2);
        c.put(1, 10); c.put(2, 20); c.put(1, 99);
        assert(c.get(1).value() == 99);
        assert(c.size() == 2);
        c.put(3, 30); // evicts 2 (1 was recently updated)
        assert(!c.get(2).has_value());
    }
    // Erase
    {
        LRUCache<std::string, int> c(3);
        c.put("x", 1); c.put("y", 2);
        assert(c.erase("x"));
        assert(!c.erase("x"));
        assert(c.size() == 1);
    }
    // Concurrent access from 4 threads
    {
        LRUCache<int, int> c(50);
        std::thread threads[4];
        for (int t = 0; t < 4; ++t) {
            threads[t] = std::thread([&c, t]() {
                for (int i = 0; i < 500; ++i) {
                    int key = (t * 500 + i) % 200;
                    c.put(key, i);
                    c.get(key);
                    if (i % 10 == 0) c.erase(key);
                }
            });
        }
        for (auto& th : threads) th.join();
        assert(c.size() <= 50);
    }
    return 0;
}
