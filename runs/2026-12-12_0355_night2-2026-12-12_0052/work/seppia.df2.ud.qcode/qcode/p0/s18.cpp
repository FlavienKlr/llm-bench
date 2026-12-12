#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <cassert>
#include <thread>
#include <string>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (order_.size() >= capacity_) {
            auto& back = order_.back();
            map_.erase(back.first);
            order_.pop_back();
        }
        order_.push_front({key, value});
        map_[key] = order_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mtx_);
        return map_.size();
    }

private:
    std::size_t capacity_;
    mutable std::mutex mtx_;
    std::list<std::pair<K, V>> order_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Basic get/put
    {
        LRUCache<int, int> c(3);
        c.put(1, 10);
        c.put(2, 20);
        c.put(3, 30);
        assert(c.get(1).value() == 10);
        assert(c.get(2).value() == 20);
        assert(c.get(3).value() == 30);
        assert(!c.get(4).has_value());
    }

    // Eviction order: accessing 1 then adding 4 should evict 2
    {
        LRUCache<int, int> c(3);
        c.put(1, 10);
        c.put(2, 20);
        c.put(3, 30);
        c.get(1);       // 1 becomes most recent
        c.put(4, 40);   // evicts 2 (LRU)
        assert(!c.get(2).has_value());
        assert(c.get(1).value() == 10);
        assert(c.get(3).value() == 30);
        assert(c.get(4).value() == 40);
    }

    // Update existing key moves to front
    {
        LRUCache<int, int> c(3);
        c.put(1, 10);
        c.put(2, 20);
        c.put(3, 30);
        c.put(1, 100);  // update, 1 is now most recent
        c.put(4, 40);   // evicts 2
        assert(!c.get(2).has_value());
        assert(c.get(1).value() == 100);
    }

    // Erase
    {
        LRUCache<int, std::string> c(3);
        c.put(1, std::string("one"));
        c.put(2, std::string("two"));
        c.put(3, std::string("three"));
        assert(c.erase(2));
        assert(!c.get(2).has_value());
        assert(!c.erase(2));
        assert(c.size() == 2);
        assert(c.get(1).value() == "one");
        assert(c.get(3).value() == "three");
    }

    // Capacity = 1
    {
        LRUCache<int, int> c(1);
        c.put(1, 100);
        assert(c.get(1).value() == 100);
        c.put(2, 200);
        assert(!c.get(1).has_value());
        assert(c.get(2).value() == 200);
    }

    // Concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        constexpr int numThreads = 4;
        constexpr int opsPerThread = 500;

        std::thread threads[numThreads];
        for (int t = 0; t < numThreads; ++t) {
            threads[t] = std::thread([&cache, t]() {
                for (int i = 0; i < opsPerThread; ++i) {
                    int key = (t * opsPerThread + i) % 200;
                    cache.put(key, i);
                    cache.get(key);
                    if (i % 5 == 0) cache.erase(key);
                }
            });
        }
        for (auto& th : threads) th.join();
        assert(cache.size() <= 50);
    }

    // Concurrent eviction correctness
    {
        LRUCache<int, int> cache(10);
        constexpr int numThreads = 4;
        constexpr int opsPerThread = 300;
        std::atomic<int> hits{0};

        std::thread threads[numThreads];
        for (int t = 0; t < numThreads; ++t) {
            threads[t] = std::thread([&cache, &hits, t]() {
                for (int i = 0; i < opsPerThread; ++i) {
                    int key = i % 20;
                    cache.put(key, t * 1000 + i);
                    if (cache.get(key).has_value()) hits++;
                }
            });
        }
        for (auto& th : threads) th.join();
        assert(cache.size() <= 10);
        assert(hits > 0);
    }

    return 0;
}
