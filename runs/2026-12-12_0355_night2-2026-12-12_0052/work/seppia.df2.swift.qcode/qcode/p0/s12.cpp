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
        if (order_.size() == capacity_) {
            map_.erase(order_.back().first);
            order_.pop_back();
        }
        order_.push_front({key, value});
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
    mutable std::mutex mu_;
    std::list<std::pair<K, V>> order_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Test 1: Basic put and get
    {
        LRUCache<int, int> c(3);
        c.put(1, 100);
        c.put(2, 200);
        c.put(3, 300);
        assert(c.get(1).value() == 100);
        assert(c.get(2).value() == 200);
        assert(c.get(3).value() == 300);
    }

    // Test 2: Eviction order — LRU item evicted first
    {
        LRUCache<int, std::string> c(3);
        c.put(1, std::string("one"));
        c.put(2, std::string("two"));
        c.put(3, std::string("three"));
        // Access 1 to make it most recently used
        c.get(1);
        // Insert 4, should evict 2 (LRU)
        c.put(4, std::string("four"));
        assert(!c.get(2).has_value());  // evicted
        assert(c.get(1).has_value());
        assert(c.get(3).has_value());
        assert(c.get(4).has_value());
    }

    // Test 3: Update existing key refreshes position
    {
        LRUCache<int, int> c(2);
        c.put(1, 10);
        c.put(2, 20);
        c.put(1, 11);  // update, now 2 is LRU
        c.put(3, 30);  // should evict 2
        assert(!c.get(2).has_value());
        assert(c.get(1).value() == 11);
        assert(c.get(3).value() == 30);
    }

    // Test 4: Erase
    {
        LRUCache<int, int> c(3);
        c.put(1, 10);
        c.put(2, 20);
        c.put(3, 30);
        assert(c.erase(2) == true);
        assert(!c.get(2).has_value());
        assert(c.erase(99) == false);
        assert(c.size() == 2);
    }

    // Test 5: Concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        constexpr int num_threads = 4;
        constexpr int ops = 1000;
        std::thread threads[num_threads];
        for (int t = 0; t < num_threads; ++t) {
            threads[t] = std::thread([&cache, t]() {
                for (int i = 0; i < ops; ++i) {
                    int key = (t * ops + i) % 200;
                    cache.put(key, t * ops + i);
                    cache.get(key);
                    if (i % 5 == 0) cache.erase(key + 1);
                }
            });
        }
        for (auto& th : threads) th.join();
        // Should still be valid and within capacity
        assert(cache.size() <= 50);
    }

    return 0;
}
