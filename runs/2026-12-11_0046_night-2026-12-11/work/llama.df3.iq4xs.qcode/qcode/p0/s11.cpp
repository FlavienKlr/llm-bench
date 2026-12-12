#include <cassert>
#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <thread>
#include <string>

template<typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    // Returns cached value or std::nullopt if key not present.
    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        items_.splice(items_.begin(), items_, it->second);
        return it->second->second;
    }

    // Insert or update key-value pair; evicts LRU if over capacity.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        if (items_.size() == capacity_) {
            auto& back = items_.back();
            map_.erase(back.first);
            items_.pop_back();
        }
        items_.emplace_front(key, value);
        map_[key] = items_.begin();
    }

    // Returns true if key was erased.
    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.size();
    }

private:
    std::size_t capacity_;
    std::mutex mutex_;
    std::list<std::pair<K, V>> items_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Test 1: Basic put/get
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(3, 300);
        assert(cache.get(1).value() == 100);
        assert(cache.get(2).value() == 200);
        assert(cache.get(3).value() == 300);
    }

    // Test 2: Eviction order — accessing 1 makes 2 the LRU
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        cache.get(1);           // order: 1 (MRU), 3, 2 (LRU)
        cache.put(4, 40);       // evicts 2
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
        assert(cache.get(4).value() == 40);
    }

    // Test 3: Update existing key refreshes position
    {
        LRUCache<int, std::string> cache(2);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(1, "ONE");   // updates value, 1 becomes MRU
        cache.put(3, "three"); // evicts 2 (LRU)
        assert(cache.get(1).value() == "ONE");
        assert(!cache.get(2).has_value());
        assert(cache.get(3).value() == "three");
    }

    // Test 4: Erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2) == true);
        assert(!cache.get(2).has_value());
        assert(cache.erase(2) == false);
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
        assert(cache.size() == 2);
    }

    // Test 5: Capacity of 1
    {
        LRUCache<int, int> cache(1);
        cache.put(1, 1);
        cache.put(2, 2);
        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == 2);
    }

    // Test 6: Concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        constexpr int num_threads = 4;
        constexpr int ops_per_thread = 5000;
        std::thread threads[num_threads];

        for (int t = 0; t < num_threads; ++t) {
            threads[t] = std::thread([&cache, t]() {
                for (int i = 0; i < ops_per_thread; ++i) {
                    int key = (t * ops_per_thread + i) % 100;
                    cache.put(key, key * 10);
                    cache.get(key);
                    if (i % 7 == 0) {
                        cache.erase(key);
                    }
                }
            });
        }
        for (auto& th : threads) th.join();

        // Cache must still be in a consistent state (size <= capacity)
        assert(cache.size() <= 50);
    }

    return 0;
}
