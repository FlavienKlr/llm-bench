#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <cassert>
#include <thread>
#include <string>
#include <vector>
#include <algorithm>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(size_t capacity) : capacity_(capacity) {}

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
            auto& last = order_.back();
            map_.erase(last.first);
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

    size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.size();
    }

    bool contains(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.count(key) > 0;
    }

private:
    size_t capacity_;
    std::mutex mutable mutex_;
    std::list<std::pair<K, V>> order_; // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Test 1: Basic put and get
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(3, 300);
        assert(cache.get(1).value() == 100);
        assert(cache.get(2).value() == 200);
        assert(cache.get(3).value() == 300);
        assert(!cache.get(4).has_value());
    }

    // Test 2: Eviction order (LRU evicted first)
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        // Access key 1 to make it MRU; key 2 is now LRU
        assert(cache.get(1).value() == 10);
        // Insert 4 → evicts key 2 (LRU)
        cache.put(4, 40);
        assert(!cache.contains(2));
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
        assert(cache.get(4).value() == 40);
    }

    // Test 3: Update existing key
    {
        LRUCache<int, std::string> cache(2);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(1, "ONE"); // update, doesn't grow size
        assert(cache.size() == 2);
        assert(cache.get(1).value() == "ONE");
        assert(cache.get(2).value() == "two");
    }

    // Test 4: Erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2) == true);
        assert(!cache.contains(2));
        assert(cache.erase(2) == false);
        assert(cache.size() == 2);
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
    }

    // Test 5: Eviction after update makes updated key MRU
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.put(3, 3);
        cache.put(1, 11); // update key 1 → now MRU
        cache.put(4, 4);  // evicts LRU which is now 2
        assert(!cache.contains(2));
        assert(cache.get(1).value() == 11);
        assert(cache.get(3).value() == 3);
        assert(cache.get(4).value() == 4);
    }

    // Test 6: Concurrent access from 4 threads
    {
        LRUCache<int, int> cache(100);
        // Pre-fill
        for (int i = 0; i < 50; ++i) cache.put(i, i * 10);

        constexpr int numThreads = 4;
        std::vector<std::thread> threads;
        std::atomic<int> okOps{0};

        for (int t = 0; t < numThreads; ++t) {
            threads.emplace_back([&cache, &okOps, t]() {
                for (int i = 0; i < 1000; ++i) {
                    int key = (t * 1000 + i) % 200;
                    int val = t * 10000 + i;
                    if (i % 3 == 0) {
                        cache.put(key, val);
                    } else if (i % 3 == 1) {
                        cache.get(key);
                    } else {
                        cache.erase(key);
                    }
                    okOps.fetch_add(1, std::memory_order_relaxed);
                }
            });
        }

        for (auto& th : threads) th.join();
        assert(okOps.load() == numThreads * 1000);
        // Cache should not exceed capacity
        assert(cache.size() <= 100);
    }

    return 0;
}
