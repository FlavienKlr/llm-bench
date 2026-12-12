#include <cassert>
#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        items_.splice(items_.begin(), items_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing key, move to front
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        if (items_.size() >= capacity_) {
            // Evict least recently used (back of list)
            auto back = items_.back();
            map_.erase(back.first);
            items_.pop_back();
        }
        items_.push_front({key, value});
        map_[key] = items_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.size();
    }

    // Expose order (front = MRU) for testing only
    std::vector<K> order() const {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<K> result;
        for (auto& p : items_) result.push_back(p.first);
        return result;
    }

private:
    using Item = std::pair<K, V>;
    std::size_t capacity_;
    mutable std::mutex mutex_;
    std::list<Item> items_;  // front=MRU, back=LRU
    std::unordered_map<K, decltype(items_.begin())> map_;
};

int main() {
    // Test 1: Basic put and get
    {
        LRUCache<int, std::string> cache(2);
        cache.put(1, "one");
        cache.put(2, "two");
        assert(cache.get(1) == "one");
        assert(cache.get(2) == "two");
    }

    // Test 2: Eviction order — accessing 1 makes 2 the LRU
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.get(1);         // 1 is now MRU, 2 is LRU
        cache.put(3, 30);     // should evict 2
        assert(!cache.get(2).has_value());
        assert(cache.get(1) == 10);
        assert(cache.get(3) == 30);
    }

    // Test 3: Update existing key refreshes it
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(1, 100);   // update, 1 becomes MRU
        cache.put(3, 30);    // evicts 2
        assert(!cache.get(2).has_value());
        assert(cache.get(1) == 100);
        assert(cache.get(3) == 30);
    }

    // Test 4: Erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.put(3, 3);
        assert(cache.erase(2));
        assert(!cache.get(2).has_value());
        assert(!cache.erase(99));
        assert(cache.size() == 2);
    }

    // Test 5: Concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        // Pre-populate
        for (int i = 0; i < 50; ++i) cache.put(i, i * 10);

        std::vector<std::thread> threads;
        for (int t = 0; t < 4; ++t) {
            threads.emplace_back([&cache, t]() {
                for (int i = 0; i < 200; ++i) {
                    int key = (t * 50 + i) % 100;
                    cache.put(key, key * 100);
                    cache.get(key % 50);
                    if (i % 7 == 0) cache.erase(key);
                }
            });
        }
        for (auto& th : threads) th.join();

        // Sanity: size should be within bounds
        assert(cache.size() <= 50);
        std::cout << "All tests passed.\n";
    }
}
