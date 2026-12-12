#include <cassert>
#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <thread>
#include <iostream>

template<typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        list_.splice(list_.begin(), list_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing key, move to front
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        if (list_.size() >= capacity_) {
            // Evict least recently used (back of list)
            auto& back = list_.back();
            map_.erase(back.first);
            list_.pop_back();
        }
        list_.push_front({key, value});
        map_[key] = list_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mu_);
        return map_.size();
    }

    std::optional<V> peek_lru() {
        std::lock_guard<std::mutex> lock(mu_);
        if (list_.empty()) return std::nullopt;
        return list_.back().second;
    }

    std::optional<V> peek_mru() {
        std::lock_guard<std::mutex> lock(mu_);
        if (list_.empty()) return std::nullopt;
        return list_.front().second;
    }

private:
    std::size_t capacity_;
    std::list<std::pair<K, V>> list_; // front = MRU, back = LRU
    std::unordered_map<K, decltype(list_.begin())> map_;
    mutable std::mutex mu_;
};

int main() {
    // Test 1: Basic put and get
    {
        LRUCache<int, std::string> cache(3);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(3, "three");
        assert(cache.get(1).value() == "one");
        assert(cache.get(2).value() == "two");
        assert(cache.get(3).value() == "three");
        assert(cache.size() == 3);
    }

    // Test 2: Eviction order
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        // Access 1 to make it MRU, order now: 2(LRU), 3, 1(MRU)
        cache.get(1);
        // Insert 4 evicts LRU which is 2
        cache.put(4, 40);
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
        assert(cache.get(4).value() == 40);
        assert(cache.size() == 3);
    }

    // Test 3: Update existing key
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(1, 999); // update key 1
        assert(cache.get(1).value() == 999);
        assert(cache.size() == 2);
        // Key 1 is now MRU, key 2 is LRU
        cache.put(3, 300); // evicts key 2
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 999);
        assert(cache.get(3).value() == 300);
    }

    // Test 4: Erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2));
        assert(!cache.get(2).has_value());
        assert(!cache.erase(99)); // nonexistent
        assert(cache.size() == 2);
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
    }

    // Test 5: Capacity eviction cascading
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.put(3, 3); // evicts 1
        cache.put(4, 4); // evicts 2
        assert(!cache.get(1).has_value());
        assert(!cache.get(2).has_value());
        assert(cache.get(3).value() == 3);
        assert(cache.get(4).value() == 4);
    }

    // Test 6: peek_lru / peek_mru
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.peek_lru().value() == 10);
        assert(cache.peek_mru().value() == 30);
    }

    // Test 7: Concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        constexpr int num_threads = 4;
        constexpr int ops_per_thread = 5000;
        std::vector<std::thread> threads;

        for (int t = 0; t < num_threads; ++t) {
            threads.emplace_back([&cache, t]() {
                for (int i = 0; i < ops_per_thread; ++i) {
                    int key = (t * ops_per_thread + i) % 200;
                    cache.put(key, key * 10 + t);
                    cache.get(key);
                    if (i % 7 == 0) {
                        cache.erase(key);
                    }
                }
            });
        }

        for (auto& th : threads) th.join();

        // Cache should never exceed capacity
        assert(cache.size() <= 50);
    }

    // Test 8: Concurrent mixed operations stress
    {
        LRUCache<int, int> cache(10);
        std::atomic<int> sum{0};
        std::vector<std::thread> threads;

        for (int t = 0; t < 4; ++t) {
            threads.emplace_back([&cache, t]() {
                for (int i = 0; i < 2000; ++i) {
                    int key = i % 30;
                    cache.put(key, t * 1000 + i);
                    auto val = cache.get(key);
                    if (val.has_value()) {
                        sum += val.value();
                    }
                    cache.erase(key);
                }
            });
        }

        for (auto& th : threads) th.join();
        // If we get here without crash/deadlock, concurrency tests pass
        assert(cache.size() <= 10);
    }

    std::cout << "All tests passed!\n";
    return 0;
}
