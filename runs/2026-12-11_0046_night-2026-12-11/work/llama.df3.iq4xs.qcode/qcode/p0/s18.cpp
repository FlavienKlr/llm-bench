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
        // Evict if at capacity
        if (list_.size() >= capacity_) {
            auto& back = list_.back();
            map_.erase(back.first);
            list_.pop_back();
        }
        // Insert at front
        list_.emplace_front(key, value);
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

    // Returns keys from most-recently-used to least-recently-used
    std::vector<K> keys() {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<K> result;
        for (auto& pair : list_) result.push_back(pair.first);
        return result;
    }

private:
    std::size_t capacity_;
    std::mutex mutex_;
    std::list<std::pair<K, V>> list_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Test 1: Basic put and get
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 100);
        cache.put(2, 200);
        assert(cache.get(1).value() == 100);
        assert(cache.get(2).value() == 200);
        assert(!cache.get(3).has_value());
    }

    // Test 2: Eviction order (LRU eviction)
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        // Access key 1 to make it recently used
        cache.get(1);
        // Add key 4, should evict key 2 (least recently used)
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
        cache.put(1, 99);  // Update key 1
        assert(cache.get(1).value() == 99);
        assert(cache.size() == 2);
        // Key 1 was updated, so key 2 is now LRU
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
        assert(!cache.erase(99));
        assert(cache.size() == 2);
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
        // After erase, eviction targets remaining LRU
        cache.put(4, 40);
        assert(cache.size() == 3);
        // 1 was less recently used than 3, but 1 is still there unless evicted
        // Actually after erasing 2, 1 was accessed? No. Insertion order: 1,3 after erase.
        // Most recent: 3, then 1. So 1 is LRU, eviction on next put removes 1... but we just put 4.
        // After put(1,10), put(2,20), put(3,30): order is 3,2,1. Erase 2: order is 3,1. Put 4: size=3, evict 1.
        // Wait, we still have capacity 3. After erase, size=2. Put 4 brings size to 3, no eviction.
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
        assert(cache.get(4).value() == 40);
        // Now size=3, next put should evict LRU which is 1
        cache.put(5, 50);
        assert(!cache.get(1).has_value());
        assert(cache.get(3).value() == 30);
        assert(cache.get(4).value() == 40);
        assert(cache.get(5).value() == 50);
    }

    // Test 5: Eviction order detailed
    {
        LRUCache<int, std::string> cache(2);
        cache.put(1, std::string("one"));
        cache.put(2, std::string("two"));
        cache.get(1);           // 1 is now most recent
        cache.put(3, std::string("three"));  // evict 2
        assert(!cache.get(2).has_value());
        auto ks = cache.keys();
        assert(ks.size() == 2);
        assert(ks[0] == 3);  // most recent
        assert(ks[1] == 1);
    }

    // Test 6: Concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        // Pre-populate
        for (int i = 0; i < 50; ++i) cache.put(i, i * 10);

        auto worker = [&cache](int id) {
            std::mt19937 rng(id);
            for (int iter = 0; iter < 1000; ++iter) {
                int key = rng() % 100;
                if (key < 50) {
                    auto val = cache.get(key);
                    // Value might have been evicted, that's fine
                    (void)val;
                } else {
                    cache.put(key, key * 10);
                }
                if (iter % 10 == 0) {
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

        // If we reach here without crash/deadlock, concurrency test passes
        assert(cache.size() <= 50);
    }

    std::cout << "All tests passed." << std::endl;
    return 0;
}
