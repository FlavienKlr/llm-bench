#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <cassert>
#include <thread>
#include <string>
#include <random>
#include <iostream>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        list_.splice(list_.begin(), list_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        if (list_.size() >= capacity_) {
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

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.size();
    }

private:
    std::size_t capacity_;
    std::list<std::pair<K, V>> list_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
    mutable std::mutex mutex_;
};

int main() {
    // Test 1: basic put and get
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

    // Test 2: eviction order (least recently used evicted)
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        // Access 1 to make it recently used
        cache.get(1);
        // Insert 4, should evict 2 (least recently used)
        cache.put(4, 40);
        assert(cache.get(1).has_value());
        assert(!cache.get(2).has_value());
        assert(cache.get(3).has_value());
        assert(cache.get(4).has_value());
        assert(cache.size() == 3);
    }

    // Test 3: update existing key
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(1, 100); // update
        assert(cache.get(1).value() == 100);
        assert(cache.size() == 2);
        // Now 1 is most recently used, insert 3 should evict 2
        cache.put(3, 30);
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 100);
    }

    // Test 4: erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2) == true);
        assert(!cache.get(2).has_value());
        assert(cache.erase(2) == false);
        assert(cache.size() == 2);
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
    }

    // Test 5: eviction when capacity is 1
    {
        LRUCache<int, int> cache(1);
        cache.put(1, 10);
        cache.put(2, 20);
        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == 20);
        assert(cache.size() == 1);
    }

    // Test 6: concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        // Pre-populate
        for (int i = 0; i < 50; ++i) cache.put(i, i * 10);

        constexpr int numThreads = 4;
        constexpr int opsPerThread = 1000;
        std::vector<std::thread> threads;

        for (int t = 0; t < numThreads; ++t) {
            threads.emplace_back([&cache, t]() {
                std::mt19937 rng(t + 42);
                for (int i = 0; i < opsPerThread; ++i) {
                    int key = static_cast<int>(rng() % 100);
                    if (rng() % 3 == 0) {
                        cache.put(key, key * 10);
                    } else if (rng() % 3 == 1) {
                        cache.get(key);
                    } else {
                        cache.erase(key);
                    }
                }
            });
        }
        for (auto& th : threads) th.join();
        // If we get here without crash/undefined behavior, concurrency test passes
        assert(cache.size() <= 50);
    }

    std::cout << "All tests passed.\n";
    return 0;
}
