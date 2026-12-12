#include <cassert>
#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <thread>
#include <iostream>

template <typename K, typename V>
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
            // Update existing value and move to front
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        // Evict if at capacity
        if (list_.size() >= capacity_) {
            auto& back = list_.back();
            map_.erase(back.first);
            list_.pop_back();
        }
        // Insert new entry at front
        list_.emplace_front(key, value);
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

    std::size_t size() {
        std::lock_guard<std::mutex> lock(mu_);
        return list_.size();
    }

    bool contains(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        return map_.find(key) != map_.end();
    }

private:
    std::size_t capacity_;
    std::mutex mu_;
    std::list<std::pair<K, V>> list_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Test 1: Basic put/get
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.get(1).value() == 10);
        assert(cache.get(2).value() == 20);
        assert(cache.get(3).value() == 30);
    }

    // Test 2: Eviction order (LRU)
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        // Access key 1 to make it recently used
        cache.get(1);
        // Insert key 4, should evict key 2 (least recently used)
        cache.put(4, 40);
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
        assert(cache.get(4).value() == 40);
    }

    // Test 3: Update existing key
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(1, 99); // Update
        assert(cache.get(1).value() == 99);
        assert(cache.size() == 2);
        // Key 1 is now most recent, so 2 should be evicted next
        cache.put(3, 30);
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 99);
        assert(cache.get(3).value() == 30);
    }

    // Test 4: Erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2));
        assert(!cache.get(2).has_value());
        assert(!cache.erase(2)); // Erasing non-existent returns false
        assert(cache.size() == 2);
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
    }

    // Test 5: Capacity 1
    {
        LRUCache<int, int> cache(1);
        cache.put(1, 10);
        cache.put(2, 20);
        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == 20);
    }

    // Test 6: Miss returns nullopt
    {
        LRUCache<std::string, int> cache(5);
        assert(!cache.get("missing").has_value());
        cache.put("a", 1);
        assert(cache.get("a").value() == 1);
        assert(!cache.get("b").has_value());
    }

    // Test 7: Concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        constexpr int num_threads = 4;
        constexpr int ops_per_thread = 500;
        std::atomic<int> total_puts{0};

        auto worker = [&](int id) {
            for (int i = 0; i < ops_per_thread; ++i) {
                int key = (id * 100 + i) % 100;
                int val = id * 1000 + i;

                cache.put(key, val);
                ++total_puts;

                auto result = cache.get(key);
                // Value might have been evicted by another thread, that's fine
                (void)result;

                if (i % 10 == 0) {
                    cache.erase(key);
                }
            }
        };

        std::thread t1(worker, 0);
        std::thread t2(worker, 1);
        std::thread t3(worker, 2);
        std::thread t4(worker, 3);

        t1.join();
        t2.join();
        t3.join();
        t4.join();

        assert(total_puts == num_threads * ops_per_thread);
        // Cache should still be valid and within capacity
        assert(cache.size() <= 50);
    }

    std::cout << "All tests passed." << std::endl;
    return 0;
}
