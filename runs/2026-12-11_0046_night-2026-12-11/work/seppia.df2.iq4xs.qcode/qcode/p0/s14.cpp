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
        if (list_.size() == capacity_) {
            // Evict least recently used (back of list)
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
    std::list<std::pair<K, V>> list_; // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
    std::mutex mutex_;
};

int main() {
    // Test 1: Basic put and get
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        assert(cache.get(1).value() == 10);
        assert(cache.get(2).value() == 20);
        assert(!cache.get(3).has_value());
    }

    // Test 2: Eviction order — accessing a key makes it MRU
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.get(1);        // 1 is now MRU, 2 is LRU
        cache.put(3, 300);   // evicts 2 (LRU)
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 100);
        assert(cache.get(3).value() == 300);
        assert(cache.size() == 2);
    }

    // Test 3: Update existing key moves it to front, no eviction
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(1, 99);    // update, 1 becomes MRU
        assert(cache.get(1).value() == 99);
        assert(cache.size() == 2);
        cache.put(3, 30);    // evicts 2
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 99);
    }

    // Test 4: Erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2));
        assert(!cache.get(2).has_value());
        assert(!cache.erase(99)); // erase non-existent
        assert(cache.size() == 2);
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
    }

    // Test 5: Capacity of 1
    {
        LRUCache<int, int> cache(1);
        cache.put(1, 1);
        cache.put(2, 2); // evicts 1
        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == 2);
    }

    // Test 6: Concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        // Pre-populate
        for (int i = 0; i < 50; ++i) {
            cache.put(i, i * 10);
        }

        auto worker = [&](int id) {
            for (int j = 0; j < 1000; ++j) {
                int key = (id * 1000 + j) % 100;
                // Mix of puts and gets
                cache.put(key, j);
                auto val = cache.get(key);
                // After a put, get should always succeed
                assert(val.has_value());
                assert(val.value() == j);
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
    }

    // Test 7: Concurrent eviction pressure
    {
        LRUCache<int, int> cache(10);
        auto writer = [&](int id) {
            for (int j = 0; j < 500; ++j) {
                cache.put(id * 1000 + j, j);
            }
        };

        std::thread t1(writer, 0);
        std::thread t2(writer, 1);
        std::thread t3(writer, 2);
        std::thread t4(writer, 3);

        t1.join();
        t2.join();
        t3.join();
        t4.join();

        // Cache should not exceed capacity
        assert(cache.size() <= 10);
    }

    std::cout << "All tests passed.\n";
    return 0;
}
