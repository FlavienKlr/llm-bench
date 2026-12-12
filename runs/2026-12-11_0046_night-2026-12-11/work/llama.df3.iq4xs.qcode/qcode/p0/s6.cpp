#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <thread>
#include <unordered_map>
#include <iostream>
#include <string>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Need to promote in list, which requires a write lock upgrade
        // For simplicity with shared_mutex, we use a unique_lock
        lock.unlock();
        lock.~shared_lock();
        std::unique_lock<std::shared_mutex> ulock(mutex_);
        it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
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
            auto last = std::prev(list_.end());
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

private:
    std::size_t capacity_;
    mutable std::shared_mutex mutex_;
    std::list<std::pair<K, V>> list_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Test basic put and get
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

    // Test eviction order: accessing 1 makes 2 the LRU when 4 is inserted
    {
        LRUCache<int, std::string> cache(3);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(3, "three");
        cache.get(1); // 1 is now most recently used, 2 is LRU
        cache.put(4, "four"); // evicts 2
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == "one");
        assert(cache.get(3).value() == "three");
        assert(cache.get(4).value() == "four");
        assert(cache.size() == 3);
    }

    // Test update of existing key (no eviction, updates value, moves to front)
    {
        LRUCache<int, std::string> cache(2);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(1, "ONE"); // update existing key
        assert(cache.size() == 2);
        assert(cache.get(1).value() == "ONE");
        cache.put(3, "three"); // 2 is LRU, evicted
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == "ONE");
    }

    // Test erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2) == true);
        assert(cache.size() == 2);
        assert(!cache.get(2).has_value());
        assert(cache.erase(99) == false);
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
    }

    // Test eviction chain
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(3, 300); // evicts 1
        assert(!cache.get(1).has_value());
        cache.put(4, 400); // 2 is now LRU (1 already evicted), evicts 2
        // Wait, we did get on 3? No. After put(3), order is [3,2]. Then put(4) evicts 2.
        assert(!cache.get(2).has_value());
        assert(cache.get(3).value() == 300);
        assert(cache.get(4).value() == 400);
    }

    // Concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        constexpr int num_threads = 4;
        constexpr int ops_per_thread = 1000;
        std::thread threads[num_threads];

        for (int t = 0; t < num_threads; ++t) {
            threads[t] = std::thread([&cache, t]() {
                for (int i = 0; i < ops_per_thread; ++i) {
                    int key = (t * ops_per_thread + i) % 200;
                    if (i % 3 == 0) {
                        cache.get(key);
                    } else if (i % 3 == 1) {
                        cache.put(key, key * 10);
                    } else {
                        cache.erase(key);
                    }
                }
            });
        }

        for (auto& t : threads) t.join();

        // Verify consistency: size never exceeds capacity
        assert(cache.size() <= 50);
        // All values stored should be correct
        for (int key = 0; key < 200; ++key) {
            auto val = cache.get(key);
            if (val.has_value()) {
                assert(val.value() == key * 10);
            }
        }
    }

    std::cout << "All tests passed.\n";
    return 0;
}
