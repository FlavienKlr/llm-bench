#include <cassert>
#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

template<typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        order_.splice(order_.begin(), order_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (order_.size() >= capacity_) {
            map_.erase(order_.back().first);
            order_.pop_back();
        }
        order_.push_front({key, value});
        map_[key] = order_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.size();
    }

private:
    std::size_t capacity_;
    std::mutex mutable mutex_;
    std::list<std::pair<K, V>> order_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Test 1: Basic get/put and eviction order
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(3, 300);
        assert(cache.get(1).value() == 100); // 1 is now MRU
        cache.put(4, 400); // evicts 2 (LRU)
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 100);
        assert(cache.get(3).value() == 300);
        assert(cache.get(4).value() == 400);
        assert(cache.size() == 3);
    }

    // Test 2: Update existing key
    {
        LRUCache<int, std::string> cache(2);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(1, "ONE"); // update
        assert(cache.get(1).value() == "ONE");
        cache.put(3, "three"); // should evict 2, not 1
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == "ONE");
        assert(cache.size() == 2);
    }

    // Test 3: Erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        assert(cache.erase(1) == true);
        assert(!cache.get(1).has_value());
        assert(cache.erase(1) == false);
        assert(cache.get(2).value() == 20);
        assert(cache.size() == 1);
    }

    // Test 4: Eviction after repeated gets keep items alive
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 1);
        cache.put(2, 2);
        assert(cache.get(1).value() == 1); // 1 becomes MRU
        cache.put(3, 3); // evicts 2
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 1);
        assert(cache.get(3).value() == 3);
    }

    // Test 5: Concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        std::vector<std::thread> threads;
        std::atomic<int> ready{0};

        for (int t = 0; t < 4; ++t) {
            threads.emplace_back([&cache, t]() {
                for (int i = 0; i < 500; ++i) {
                    int key = (t * 500 + i) % 100;
                    cache.put(key, i);
                    auto val = cache.get(key);
                    (void)val;
                    if (i % 7 == 0) cache.erase(key);
                    if (i % 13 == 0) cache.size();
                }
            });
        }
        for (auto& th : threads) th.join();
        // No crash or data race means success
        assert(cache.size() <= 50);
    }

    return 0;
}
