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
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        list_.splice(list_.begin(), list_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing key
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        if (list_.size() >= capacity_) {
            // Evict least recently used
            map_.erase(list_.back().first);
            list_.pop_back();
        }
        list_.push_front({key, value});
        map_[key] = list_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() {
        std::lock_guard<std::mutex> lock(mutex_);
        return list_.size();
    }

private:
    std::size_t capacity_;
    std::mutex mutex_;
    std::list<std::pair<K, V>> list_; // front = MRU, back = LRU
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
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(3, 300);
        // Access 1 to make it MRU; order now: 1(MRU), 3, 2(LRU)
        cache.get(1);
        // Insert 4, should evict 2 (LRU)
        cache.put(4, 400);
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 100);
        assert(cache.get(3).value() == 300);
        assert(cache.get(4).value() == 400);
        assert(cache.size() == 3);
    }

    // Test 3: Update existing key
    {
        LRUCache<int, std::string> cache(2);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(1, "ONE");
        // 1 is now MRU, 2 is LRU
        assert(cache.get(1).value() == "ONE");
        assert(cache.get(2).value() == "two");
        // Insert 3 evicts 2
        cache.put(3, "three");
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == "ONE");
    }

    // Test 4: Erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2));
        assert(!cache.get(2).has_value());
        assert(!cache.erase(2)); // already erased
        assert(cache.size() == 2);
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
    }

    // Test 5: Concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        constexpr int numThreads = 4;
        constexpr int opsPerThread = 1000;

        std::vector<std::thread> threads;
        for (int t = 0; t < numThreads; ++t) {
            threads.emplace_back([&cache, t]() {
                for (int i = 0; i < opsPerThread; ++i) {
                    int key = (t * opsPerThread + i) % 100;
                    cache.put(key, key * 10 + t);
                    cache.get(key);
                    if (i % 10 == 0) {
                        cache.erase(key);
                    }
                }
            });
        }
        for (auto& t : threads) t.join();

        // If we get here without deadlock/crash/UB, concurrency test passes
        assert(cache.size() <= 50);
    }

    std::cout << "All tests passed!" << std::endl;
    return 0;
}
