#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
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
        if (map_.size() >= capacity_) {
            auto last = std::prev(order_.end());
            map_.erase(last->first);
            order_.pop_back();
        }
        order_.push_front(key);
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
    struct Entry { V value; typename std::list<K>::iterator it; };
    std::size_t capacity_;
    mutable std::shared_mutex mu_;
    std::list<K> order_;
    std::unordered_map<K, Entry> map_;
};

int main() {
    // Test basic put/get
    {
        LRUCache<int, int> c(3);
        c.put(1, 10); c.put(2, 20); c.put(3, 30);
        assert(c.get(1).value() == 10);
        assert(c.get(2).value() == 20);
        assert(c.get(3).value() == 30);
        assert(!c.get(4).has_value());
    }

    // Test eviction order: accessing 1 makes 2 the LRU
    {
        LRUCache<int, int> c(3);
        c.put(1, 10); c.put(2, 20); c.put(3, 30);
        c.get(1);           // order: 1,3,2
        c.put(4, 40);       // evict 2
        assert(!c.get(2).has_value());
        assert(c.get(1).value() == 10);
        assert(c.get(3).value() == 30);
        assert(c.get(4).value() == 40);
    }

    // Test update existing key
    {
        LRUCache<int, std::string> c(2);
        c.put(1, "a"); c.put(2, "b");
        c.put(1, "z");  // update
        assert(c.get(1).value() == "z");
        c.put(3, "c");  // evict 2 (1 was just updated)
        assert(!c.get(2).has_value());
        assert(c.get(1).value() == "z");
    }

    // Test erase
    {
        LRUCache<int, int> c(3);
        c.put(1, 1); c.put(2, 2); c.put(3, 3);
        assert(c.erase(2));
        assert(!c.get(2).has_value());
        assert(!c.erase(99));
        assert(c.size() == 2);
        c.put(4, 4);
        assert(c.get(1).has_value());
        assert(c.get(3).has_value());
        assert(c.get(4).has_value());
    }

    // Concurrent access from 4 threads
    {
        LRUCache<int, int> c(50);
        constexpr int nThreads = 4, nOps = 500;
        std::thread threads[nThreads];
        for (int t = 0; t < nThreads; ++t) {
            threads[t] = std::thread([&c, t]() {
                for (int i = 0; i < nOps; ++i) {
                    int key = t * nOps + i;
                    c.put(key, key * 2);
                    c.get(key % 37);
                    c.erase(key % 11);
                }
            });
        }
        for (auto& th : threads) th.join();
        // Cache should not exceed capacity
        assert(c.size() <= 50);
    }

    return 0;
}
