#include <list>
#include <vector>
#include <unordered_map>
#include <optional>
#include <shared_mutex>
#include <cassert>
#include <thread>

template<typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::unique_lock lock(mu_);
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
        order_.push_front({key, value});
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

    size_t size() const {
        std::shared_lock lock(mu_);
        return map_.size();
    }

private:
    size_t capacity_;
    mutable std::shared_mutex mu_;
    std::list<std::pair<K, V>> order_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Test eviction order
    {
        LRUCache<int, std::string> c(3);
        c.put(1, "a"); c.put(2, "b"); c.put(3, "c");
        assert(c.get(1).value() == "a"); // 1 is now most recent
        c.put(4, "d");                   // evicts 2 (LRU)
        assert(!c.get(2).has_value());
        assert(c.get(1).has_value());
        assert(c.get(3).has_value());
        assert(c.get(4).value() == "d");
    }

    // Test update existing key
    {
        LRUCache<int, int> c(2);
        c.put(1, 10); c.put(2, 20);
        c.put(1, 99); // update, doesn't evict
        assert(c.size() == 2);
        assert(c.get(1).value() == 99);
        c.put(3, 30); // evicts 2
        assert(!c.get(2).has_value());
        assert(c.get(1).has_value());
    }

    // Test erase
    {
        LRUCache<int, int> c(3);
        c.put(1, 1); c.put(2, 2); c.put(3, 3);
        assert(c.erase(2));
        assert(!c.erase(2));
        assert(c.size() == 2);
        assert(!c.get(2).has_value());
        assert(c.get(1).has_value());
    }

    // Test capacity=1
    {
        LRUCache<int, int> c(1);
        c.put(1, 1); c.put(2, 2);
        assert(!c.get(1).has_value());
        assert(c.get(2).value() == 2);
    }

    // Concurrent access from 4 threads
    {
        LRUCache<int, int> c(100);
        // Seed some entries
        for (int i = 0; i < 50; ++i) c.put(i, i);

        auto worker = [&c](int tid) {
            for (int i = 0; i < 1000; ++i) {
                int key = (tid * 1000 + i) % 200;
                if (i % 3 == 0) {
                    c.put(key, tid * 1000 + i);
                } else if (i % 3 == 1) {
                    c.get(key);
                } else {
                    c.erase(key);
                }
            }
        };

        std::vector<std::thread> threads;
        for (int t = 0; t < 4; ++t) threads.emplace_back(worker, t);
        for (auto& t : threads) t.join();
        // Just verifying no crashes / data races under sanitizers
        assert(c.size() <= 100);
    }

    return 0;
}
