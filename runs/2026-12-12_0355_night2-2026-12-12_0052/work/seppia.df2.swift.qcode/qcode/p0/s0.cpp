#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <cassert>
#include <thread>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t cap) : capacity_(cap) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (order_.size() >= capacity_) {
            auto last = std::prev(order_.end());
            map_.erase(last->first);
            order_.pop_back();
        }
        order_.emplace_front(key, value);
        map_[key] = order_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mu_);
        return map_.size();
    }

private:
    std::size_t capacity_;
    std::mutex mu_;
    std::list<std::pair<K, V>> order_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Eviction order
    {
        LRUCache<int, int> c(3);
        c.put(1, 10);
        c.put(2, 20);
        c.put(3, 30);
        c.get(1);        // 1 becomes MRU
        c.put(4, 40);    // evicts 2 (LRU)
        assert(!c.get(2).has_value());
        assert(c.get(1).value() == 10);
        assert(c.get(3).value() == 30);
        assert(c.get(4).value() == 40);
    }

    // Update existing key
    {
        LRUCache<int, int> c(2);
        c.put(1, 10);
        c.put(2, 20);
        c.put(1, 99);   // update value, move to MRU
        assert(c.get(1).value() == 99);
        c.put(3, 30);   // evicts 2
        assert(!c.get(2).has_value());
        assert(c.get(1).value() == 99);
    }

    // Erase
    {
        LRUCache<int, int> c(3);
        c.put(1, 1);
        c.put(2, 2);
        assert(c.erase(1));
        assert(!c.get(1).has_value());
        assert(!c.erase(1));
        assert(c.size() == 1);
    }

    // Concurrent access from 4 threads
    {
        LRUCache<int, int> c(100);
        std::thread threads[4];
        for (int t = 0; t < 4; ++t) {
            threads[t] = std::thread([&c, t]() {
                for (int i = 0; i < 500; ++i) {
                    int key = t * 1000 + i;
                    c.put(key, i);
                    c.get(key);
                    if (i > 10) c.erase(t * 1000 + i - 10);
                }
            });
        }
        for (auto& t : threads) t.join();
    }

    return 0;
}
