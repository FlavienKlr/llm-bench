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

    // Returns a copy of the value if key exists; updates recency.
    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        items_.splice(items_.begin(), items_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing key's value and move to front
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        // Evict if at capacity
        if (items_.size() >= capacity_ && capacity_ > 0) {
            auto& back = items_.back();
            map_.erase(back.first);
            items_.pop_back();
        }
        // Insert new front
        items_.emplace_front(key, value);
        map_[key] = items_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mu_);
        return map_.size();
    }

    // Peek at key ordering without affecting recency (front = MRU).
    // Not thread-safe; intended for single-threaded test inspection.
    void getKeysMRU(std::vector<K>& out) const {
        out.clear();
        for (auto& p : items_) out.push_back(p.first);
    }

private:
    std::size_t capacity_;
    mutable std::mutex mu_;
    std::list<std::pair<K, V>> items_; // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // --- Test 1: Basic put/get ---
    {
        LRUCache<int, std::string> cache(3);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(3, "three");
        assert(cache.get(1).value() == "one");
        assert(cache.get(2).value() == "two");
        assert(cache.get(3).value() == "three");
        assert(!cache.get(4).has_value());
        assert(cache.size() == 3);
    }

    // --- Test 2: Eviction order ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(3, 300);
        // Access key 1 to make it MRU; key 2 is now LRU
        cache.get(1);
        // Insert key 4 → should evict key 2 (LRU)
        cache.put(4, 400);
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 100);
        assert(cache.get(3).value() == 300);
        assert(cache.get(4).value() == 400);
        assert(cache.size() == 3);
    }

    // --- Test 3: Update existing key ---
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(1, 99); // update value, not size
        assert(cache.size() == 2);
        assert(cache.get(1).value() == 99);
        // Key 1 was just updated so it's MRU; key 2 is LRU
        cache.put(3, 30); // evicts key 2
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 99);
    }

    // --- Test 4: Erase ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2) == true);
        assert(!cache.get(2).has_value());
        assert(cache.size() == 2);
        assert(cache.erase(2) == false); // already gone
        assert(cache.erase(99) == false);
    }

    // --- Test 5: Capacity-1 edge case ---
    {
        LRUCache<int, int> cache(1);
        cache.put(1, 10);
        cache.put(2, 20); // evicts 1
        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == 20);
    }

    // --- Test 6: Concurrent access from 4 threads ---
    {
        LRUCache<int, int> cache(50);
        constexpr int numThreads = 4;
        constexpr int numOps = 10000;
        std::thread threads[numThreads];

        for (int t = 0; t < numThreads; ++t) {
            threads[t] = std::thread([&cache, t]() {
                for (int i = 0; i < numOps; ++i) {
                    int key = (t * numOps + i) % 200;
                    if (i % 3 == 0) {
                        cache.put(key, i);
                    } else if (i % 3 == 1) {
                        cache.get(key);
                    } else {
                        cache.erase(key);
                    }
                }
            });
        }

        for (auto& th : threads) th.join();

        // Cache must still be in a valid state (size <= capacity)
        assert(cache.size() <= 50);
    }

    std::cout << "All tests passed.\n";
    return 0;
}
