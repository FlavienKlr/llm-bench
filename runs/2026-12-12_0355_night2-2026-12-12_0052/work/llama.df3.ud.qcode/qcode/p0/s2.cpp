#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>
#include <iostream>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;

        // We need write lock to update position
        lock.unlock();
        std::unique_lock<std::shared_mutex> wlock(mutex_);
        // Re-check after acquiring write lock
        it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        order_.erase(it->second.listIt);
        order_.push_front({key, it->second.value});
        it->second.listIt = std::begin(order_);
        return it->second.value;
    }

    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            order_.erase(it->second.listIt);
            map_.erase(it);
        }
        while (map_.size() >= capacity_ && !order_.empty()) {
            auto& back = order_.back();
            map_.erase(back.first);
            order_.pop_back();
        }
        order_.push_front({key, value});
        map_[key] = {value, std::begin(order_)};
    }

    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second.listIt);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return map_.size();
    }

private:
    struct Entry {
        V value;
        typename std::list<std::pair<K, V>>::iterator listIt;
    };

    std::size_t capacity_;
    mutable std::shared_mutex mutex_;
    std::list<std::pair<K, V>> order_; // front = most recent
    std::unordered_map<K, Entry> map_;
};

int main() {
    // Test 1: Basic get/put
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

    // Test 2: Eviction order (LRU)
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(3, 300);
        // Access 1 to make it recently used
        cache.get(1);
        // Insert 4, should evict 2 (least recently used)
        cache.put(4, 400);
        assert(cache.get(2) == std::nullopt);
        assert(cache.get(1).value() == 100);
        assert(cache.get(3).value() == 300);
        assert(cache.get(4).value() == 400);
    }

    // Test 3: Update existing key
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(1, 99); // update
        assert(cache.get(1).value() == 99);
        assert(cache.size() == 2);
        // After update, 2 is now the LRU
        cache.put(3, 30);
        assert(cache.get(2) == std::nullopt);
        assert(cache.get(1).value() == 99);
        assert(cache.get(3).value() == 30);
    }

    // Test 4: Erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2) == true);
        assert(cache.get(2) == std::nullopt);
        assert(cache.size() == 2);
        assert(cache.erase(99) == false);
        // After erase, remaining items still accessible
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
    }

    // Test 5: Erase affects eviction order
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.erase(1);
        cache.put(3, 30);
        assert(cache.get(1) == std::nullopt);
        assert(cache.get(2).value() == 20);
        assert(cache.get(3).value() == 30);
    }

    // Test 6: Concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        std::vector<std::thread> threads;
        std::atomic<int> successCount{0};

        for (int t = 0; t < 4; ++t) {
            threads.emplace_back([&cache, t, &successCount]() {
                for (int i = 0; i < 500; ++i) {
                    int key = (t * 500 + i) % 200;
                    cache.put(key, i);
                    auto val = cache.get(key);
                    if (val.has_value()) {
                        successCount.fetch_add(1);
                    }
                    if (i % 3 == 0) {
                        cache.erase(key);
                    }
                }
            });
        }

        for (auto& th : threads) th.join();

        // Cache should not exceed capacity
        assert(cache.size() <= 50);
        assert(successCount.load() > 0);
    }

    std::cout << "All tests passed.\n";
    return 0;
}
