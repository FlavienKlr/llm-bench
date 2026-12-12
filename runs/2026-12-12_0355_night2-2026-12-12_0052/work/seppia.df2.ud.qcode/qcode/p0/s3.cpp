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
    explicit LRUCache(std::size_t cap) : capacity_(cap) {}

    std::optional<V> get(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& val) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = val;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (order_.size() == capacity_ && capacity_ > 0) {
            auto last = std::prev(order_.end());
            map_.erase(last->first);
            order_.pop_back();
        }
        order_.emplace_front(key, val);
        map_[key] = order_.begin();
    }

    bool erase(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock lock(mu_);
        return map_.size();
    }

private:
    std::size_t capacity_;
    mutable std::shared_mutex mu_;
    std::list<std::pair<K, V>> order_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

template <typename K, typename V>
std::ostream& operator<<(std::ostream& os, const LRUCache<K, V>&) {
    return os;
}

int main() {
    // --- eviction order ---
    {
        LRUCache<int, int> c(3);
        c.put(1, 10);
        c.put(2, 20);
        c.put(3, 30);
        assert(c.get(1).value() == 10); // 1 is now MRU
        c.put(4, 40);                   // evicts 2 (LRU)
        assert(!c.get(2).has_value());
        assert(c.get(1).value() == 10);
        assert(c.get(3).value() == 30);
        assert(c.get(4).value() == 40);
    }

    // --- update existing key ---
    {
        LRUCache<int, std::string> c(2);
        c.put(1, "a");
        c.put(2, "b");
        c.put(1, "z"); // update
        assert(c.get(1).value() == "z");
        assert(c.size() == 2);
        c.put(3, "c"); // evicts 2 (LRU), 1 was updated/made MRU
        assert(!c.get(2).has_value());
        assert(c.get(1).value() == "z");
    }

    // --- erase ---
    {
        LRUCache<int, int> c(3);
        c.put(1, 100);
        c.put(2, 200);
        c.put(3, 300);
        assert(c.erase(2));
        assert(!c.erase(2));
        assert(c.size() == 2);
        assert(!c.get(2).has_value());
        c.put(4, 400); // fills to capacity
        assert(c.size() == 3);
        assert(c.get(1).has_value());
        assert(c.get(3).has_value());
        assert(c.get(4).has_value());
    }

    // --- capacity 1 ---
    {
        LRUCache<int, int> c(1);
        c.put(1, 1);
        c.put(2, 2); // evicts 1
        assert(!c.get(1).has_value());
        assert(c.get(2).value() == 2);
    }

    // --- concurrent access from 4 threads ---
    {
        LRUCache<int, int> cache(50);
        constexpr int numThreads = 4;
        constexpr int ops = 10000;

        std::thread threads[numThreads];
        for (int t = 0; t < numThreads; ++t) {
            threads[t] = std::thread([&cache, t]() {
                for (int i = 0; i < ops; ++i) {
                    int key = (t * ops + i) % 200;
                    cache.put(key, key * 10);
                    auto val = cache.get(key);
                    (void)val;
                    if (i % 7 == 0) {
                        cache.erase(key + 1);
                    }
                }
            });
        }
        for (auto& th : threads) th.join();
        assert(cache.size() <= 50);
    }

    // --- get on missing key ---
    {
        LRUCache<std::string, double> c(5);
        assert(!c.get("nope").has_value());
        c.put("yes", 3.14);
        assert(c.get("yes").value() == 3.14);
    }

    return 0;
}
