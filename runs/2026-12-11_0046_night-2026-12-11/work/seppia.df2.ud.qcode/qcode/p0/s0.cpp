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
    explicit LRUCache(std::size_t cap) : cap_(cap) {}

    std::optional<V> get(const K& key) {
        std::unique_lock lock(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& val) {
        std::unique_lock lock(mtx_);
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
        order_.push_front({key, val});
        map_[key] = order_.begin();
    }

    bool erase(const K& key) {
        std::unique_lock lock(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock lock(mtx_);
        return map_.size();
    }

private:
    std::size_t cap_;
    mutable std::shared_mutex mtx_;
    std::list<std::pair<K, V>> order_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Test eviction order
    {
        LRUCache<int, int> c(3);
        c.put(1, 10);
        c.put(2, 20);
        c.put(3, 30);
        assert(c.get(1).value() == 10);
        c.put(4, 40); // evicts 2
        assert(c.get(2) == std::nullopt);
        assert(c.get(1).value() == 10);
        assert(c.get(3).value() == 30);
        assert(c.get(4).value() == 40);
    }

    // Test update existing key
    {
        LRUCache<int, int> c(2);
        c.put(1, 10);
        c.put(2, 20);
        c.put(1, 100); // update
        assert(c.get(1).value() == 100);
        c.put(3, 30); // should evict 2, not 1
        assert(c.get(2) == std::nullopt);
        assert(c.get(1).value() == 100);
    }

    // Test erase
    {
        LRUCache<int, int> c(3);
        c.put(1, 10);
        c.put(2, 20);
        assert(c.erase(1) == true);
        assert(c.erase(1) == false);
        assert(c.get(1) == std::nullopt);
        assert(c.get(2).value() == 20);
        assert(c.size() == 1);
    }

    // Test capacity=1
    {
        LRUCache<int, int> c(1);
        c.put(1, 10);
        c.put(2, 20);
        assert(c.get(1) == std::nullopt);
        assert(c.get(2).value() == 20);
        assert(c.size() == 1);
    }

    // Concurrent access from 4 threads
    {
        LRUCache<int, int> c(50);
        constexpr int numThreads = 4;
        constexpr int opsPerThread = 500;
        std::thread threads[numThreads];

        for (int t = 0; t < numThreads; ++t) {
            threads[t] = std::thread([&c, t]() {
                for (int i = 0; i < opsPerThread; ++i) {
                    int key = t * 1000 + i;
                    c.put(key, i);
                    c.get(key);
                    if (i % 3 == 0) c.erase(key);
                }
            });
        }
        for (auto& th : threads) th.join();
        // Cache should still be consistent (size <= capacity)
        assert(c.size() <= 50);
    }

    return 0;
}
