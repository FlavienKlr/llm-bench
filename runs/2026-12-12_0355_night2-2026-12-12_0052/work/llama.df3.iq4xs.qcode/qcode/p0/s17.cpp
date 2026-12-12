#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <cassert>
#include <thread>
#include <string>
#include <iostream>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    // Returns cached value or std::nullopt if not found. Updates recency.
    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        list_.splice(list_.begin(), list_, it->second);
        return it->second->second;
    }

    // Insert or update key-value; evicts LRU if over capacity.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        if (list_.size() >= capacity_) {
            // Evict least recently used (back of list)
            auto last = list_.back();
            map_.erase(last.first);
            list_.pop_back();
        }
        list_.push_front({key, value});
        map_[key] = list_.begin();
    }

    // Erase a key. Returns true if key was found and removed.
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
        return map_.size();
    }

private:
    std::size_t capacity_;
    std::mutex mu_;
    std::list<std::pair<K, V>> list_; // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Test 1: Basic get/put
    {
        LRUCache<int, int> cache(2);
        assert(!cache.get(1).has_value());
        cache.put(1, 100);
        cache.put(2, 200);
        assert(cache.get(1).value() == 100);
        assert(cache.get(2).value() == 200);
    }

    // Test 2: Eviction order — oldest accessed item is evicted
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        // Access key 1 to make it MRU, so key 2 becomes LRU
        cache.get(1);
        cache.put(4, 40); // Should evict key 2
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
        assert(cache.get(4).value() == 40);
        assert(cache.size() == 3);
    }

    // Test 3: Update existing key (no eviction, updates value and recency)
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(1, 99); // Update existing
        assert(cache.size() == 2);
        assert(cache.get(1).value() == 99);
        cache.put(3, 30); // Should evict key 2 (LRU after update of 1)
        assert(!cache.get(2).has_value());
    }

    // Test 4: Erase
    {
        LRUCache<int, std::string> cache(3);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(3, "three");
        assert(cache.erase(2) == true);
        assert(cache.size() == 2);
        assert(!cache.get(2).has_value());
        assert(cache.erase(99) == false); // Not present
    }

    // Test 5: Capacity eviction with string values
    {
        LRUCache<int, std::string> cache(2);
        cache.put(1, "a");
        cache.put(2, "b");
        cache.put(3, "c"); // Evicts key 1
        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == "b");
        assert(cache.get(3).value() == "c");
    }

    // Test 6: Concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        constexpr int numThreads = 4;
        constexpr int numOps = 1000;
        std::thread threads[numThreads];

        for (int t = 0; t < numThreads; ++t) {
            threads[t] = std::thread([&cache, t]() {
                for (int i = 0; i < numOps; ++i) {
                    int key = (t * numOps + i) % 200;
                    cache.put(key, key * 10);
                    auto val = cache.get(key);
                    if (val.has_value()) {
                        assert(val.value() == key * 10);
                    }
                    if (i % 10 == 0) {
                        cache.erase(key);
                    }
                }
            });
        }
        for (int t = 0; t < numThreads; ++t) {
            threads[t].join();
        }
        // After concurrent ops, cache should be consistent
        assert(cache.size() <= 50);
    }

    // Test 7: Concurrent reads don't corrupt state
    {
        LRUCache<int, int> cache(20);
        for (int i = 0; i < 20; ++i) cache.put(i, i * 2);

        std::thread threads[4];
        for (int t = 0; t < 4; ++t) {
            threads[t] = std::thread([&cache]() {
                for (int i = 0; i < 500; ++i) {
                    int key = i % 20;
                    auto val = cache.get(key);
                    assert(val.has_value());
                    assert(val.value() == key * 2);
                }
            });
        }
        for (int t = 0; t < 4; ++t) {
            threads[t].join();
        }
    }

    std::cout << "All LRU cache tests passed!\n";
    return 0;
}
