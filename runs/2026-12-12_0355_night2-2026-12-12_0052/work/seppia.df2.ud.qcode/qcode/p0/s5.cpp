#include <list>
#include <unordered_map>
#include <mutex>
#include <shared_mutex>
#include <optional>
#include <cassert>
#include <thread>
#include <string>
#include <vector>
#include <iostream>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used) - need upgrade
        lock.unlock();
        std::unique_lock<std::shared_mutex> ulock(mutex_);
        list_.splice(list_.begin(), list_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        if (list_.size() >= capacity_) {
            auto last = list_.end();
            --last;
            map_.erase(last->first);
            list_.pop_back();
        }
        list_.push_front({key, value});
        map_[key] = list_.begin();
    }

    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return map_.size();
    }

    std::size_t capacity() const { return capacity_; }

private:
    std::size_t capacity_;
    std::list<std::pair<K, V>> list_;  // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
    mutable std::shared_mutex mutex_;
};

int main() {
    // Test basic put/get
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

    // Test eviction order (LRU eviction)
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        // Access 1 to make it recently used, so 2 is now LRU
        cache.get(1);
        // Add 4, should evict 2
        cache.put(4, 40);
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
        assert(cache.get(4).value() == 40);
    }

    // Test eviction when updating existing key
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(1, 100);  // update existing key
        assert(cache.size() == 2);
        assert(cache.get(1).value() == 100);
        cache.put(3, 30);  // should evict 2 (LRU)
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 100);
        assert(cache.get(3).value() == 30);
    }

    // Test erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2));
        assert(!cache.get(2).has_value());
        assert(cache.size() == 2);
        assert(!cache.erase(99));
        // 1 is now LRU, adding 4 should evict 1
        cache.put(4, 40);
        assert(!cache.get(1).has_value());
    }

    // Test capacity=1
    {
        LRUCache<int, int> cache(1);
        cache.put(1, 10);
        assert(cache.get(1).value() == 10);
        cache.put(2, 20);
        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == 20);
    }

    // Concurrent access test with 4 threads
    {
        LRUCache<int, int> cache(50);
        constexpr int numThreads = 4;
        constexpr int numOps = 500;
        std::vector<std::thread> threads;

        for (int t = 0; t < numThreads; ++t) {
            threads.emplace_back([&cache, t]() {
                for (int i = 0; i < numOps; ++i) {
                    int key = t * numOps + i;
                    cache.put(key, key * 2);
                    cache.get(key);
                    if (i % 10 == 0) {
                        cache.erase(key - 1);
                    }
                }
            });
        }

        for (auto& t : threads) t.join();

        // After concurrent ops, cache should not exceed capacity
        assert(cache.size() <= cache.capacity());
    }

    // Concurrent read/write with overlapping keys
    {
        LRUCache<int, int> cache(20);
        std::atomic<bool> done{false};
        std::vector<std::thread> threads;

        for (int t = 0; t < 4; ++t) {
            threads.emplace_back([&cache, t, &done]() {
                for (int i = 0; !done.load(); ++i) {
                    int key = i % 25;
                    cache.put(key, i);
                    auto val = cache.get(key);
                    (void)val;
                    if (i > 1000) break;
                }
            });
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        done = true;

        for (auto& t : threads) t.join();
        assert(cache.size() <= 20);
    }

    std::cout << "All tests passed.\n";
    return 0;
}
