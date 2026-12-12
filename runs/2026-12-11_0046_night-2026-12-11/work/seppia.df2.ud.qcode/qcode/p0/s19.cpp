#include <cassert>
#include <list>
#include <mutex>
#include <shared_mutex>
#include <thread>
#include <unordered_map>
#include <iostream>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : cap_(capacity) {}

    // Returns pointer to value if key exists, nullptr otherwise.
    // Moves key to most-recently-used position.
    V* get(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return nullptr;
        // Move to front (most recently used)
        order_.splice(order_.begin(), order_, it->second.second);
        return &(it->second.second->second);
    }

    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing value, move to front
            it->second.second->second = value;
            order_.splice(order_.begin(), order_, it->second.second);
            return;
        }
        if (map_.size() >= cap_) {
            // Evict least recently used (back of list)
            auto& back = order_.back();
            map_.erase(back.first);
            order_.pop_back();
        }
        // Insert new entry at front
        order_.push_front(key);
        map_[key] = {std::prev(order_.begin()), value};
    }

    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second.second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return map_.size();
    }

    bool empty() const { return size() == 0; }

private:
    using ListIter = typename std::list<K>::iterator;
    std::size_t cap_;
    std::shared_mutex mutex_;
    std::list<K> order_; // front = MRU, back = LRU
    std::unordered_map<K, std::pair<ListIter, V>> map_;
};

int main() {
    // --- Test 1: Basic get/put ---
    {
        LRUCache<int, std::string> cache(3);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(3, "three");
        assert(cache.size() == 3);
        assert(*cache.get(1) == "one");
        assert(*cache.get(2) == "two");
        assert(*cache.get(3) == "three");
        assert(cache.get(99) == nullptr);
    }

    // --- Test 2: Eviction order ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(3, 300);
        // Access 1 to make it MRU; order: 1(MRU), 3, 2(LRU)
        cache.get(1);
        // Insert 4 → evicts 2 (LRU)
        cache.put(4, 400);
        assert(cache.size() == 3);
        assert(cache.get(2) == nullptr);  // evicted
        assert(cache.get(1) != nullptr);
        assert(cache.get(3) != nullptr);
        assert(cache.get(4) != nullptr);
    }

    // --- Test 3: Update existing key ---
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(1, 11); // update, doesn't grow size
        assert(cache.size() == 2);
        assert(*cache.get(1) == 11);
        // 1 is now MRU, 2 is LRU. Add 3 → evicts 2
        cache.put(3, 30);
        assert(cache.get(2) == nullptr);
        assert(*cache.get(1) == 11);
        assert(*cache.get(3) == 30);
    }

    // --- Test 4: Erase ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.put(3, 3);
        assert(cache.erase(2) == true);
        assert(cache.size() == 2);
        assert(cache.get(2) == nullptr);
        assert(cache.erase(99) == false);
        assert(cache.size() == 2);
        // After erase, remaining order: 3(MRU), 1(LRU)
        cache.put(4, 4);
        assert(cache.get(1) == nullptr); // 1 was LRU, evicted
        assert(*cache.get(3) == 3);
        assert(*cache.get(4) == 4);
    }

    // --- Test 5: Concurrent access from 4 threads ---
    {
        LRUCache<int, int> cache(50);
        constexpr int numThreads = 4;
        constexpr int numOps = 1000;

        std::thread threads[numThreads];
        for (int t = 0; t < numThreads; ++t) {
            threads[t] = std::thread([&cache, t]() {
                for (int i = 0; i < numOps; ++i) {
                    int key = t * numOps + i;
                    cache.put(key % 200, key);
                    cache.get(key % 200);
                    if (i % 10 == 0) {
                        cache.erase((key + 1) % 200);
                    }
                }
            });
        }
        for (int t = 0; t < numThreads; ++t) {
            threads[t].join();
        }
        // Cache should still be valid and respect capacity
        assert(cache.size() <= 50);
        std::cout << "All tests passed.\n";
    }

    return 0;
}
