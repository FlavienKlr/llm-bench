#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {
        assert(capacity > 0 && "Capacity must be positive");
    }

    std::optional<V> get(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        lru_.splice(lru_.begin(), lru_, it->second.listIt);
        return it->second.value;
    }

    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second.value = value;
            lru_.splice(lru_.begin(), lru_, it->second.listIt);
            return;
        }
        if (map_.size() >= capacity_) {
            map_.erase(lru_.back().first);
            lru_.pop_back();
        }
        lru_.emplace_front(key, value);
        map_[key] = Entry{value, lru_.begin()};
    }

    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        lru_.erase(it->second.listIt);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return map_.size();
    }

    bool contains(const K& key) {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return map_.count(key) > 0;
    }

private:
    struct Entry { V value; typename std::list<K>::iterator listIt; };
    std::size_t capacity_;
    std::list<K> lru_;  // front = MRU, back = LRU
    std::unordered_map<K, Entry> map_;
    mutable std::shared_mutex mutex_;
};

// Helper to convert order list to string for comparison
template <typename K>
std::string keysStr(const std::list<K>& keys) {
    std::ostringstream ss;
    bool first = true;
    for (auto& k : keys) {
        if (!first) ss << ",";
        ss << k;
        first = false;
    }
    return ss.str();
}

int main() {
    // --- Test 1: Basic insertion and retrieval ---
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

    // --- Test 2: Eviction order (LRU evicted) ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        // Access 1 to make it MRU: order now MRU->LRU = 1,3,2
        assert(cache.get(1).value() == 10);
        // Insert 4, evicts LRU which is 2
        cache.put(4, 40);
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
        assert(cache.get(4).value() == 40);
        assert(cache.size() == 3);
    }

    // --- Test 3: Update existing key refreshes its position ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        // Update 1 to make MRU: order = 1,3,2
        cache.put(1, 99);
        assert(cache.get(1).value() == 99);
        // Insert 4, evicts 2 (LRU)
        cache.put(4, 40);
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 99);
        assert(cache.get(3).value() == 30);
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
        assert(cache.erase(99) == false);
        // LRU is now 1; insert 4 evicts 1
        cache.put(4, 40);
        assert(!cache.get(1).has_value());
        assert(cache.get(3).value() == 30);
        assert(cache.get(4).value() == 40);
    }

    // --- Test 5: Capacity=1 edge case ---
    {
        LRUCache<int, int> cache(1);
        cache.put(1, 10);
        cache.put(2, 20);
        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == 20);
        assert(cache.size() == 1);
    }

    // --- Test 6: Concurrent access from 4 threads ---
    {
        LRUCache<int, int> cache(100);
        constexpr int numThreads = 4;
        constexpr int opsPerThread = 1000;

        std::vector<std::thread> threads;
        threads.reserve(numThreads);

        for (int t = 0; t < numThreads; ++t) {
            threads.emplace_back([&cache, t]() {
                for (int i = 0; i < opsPerThread; ++i) {
                    int key = t * opsPerThread + i;
                    cache.put(key, key * 2);
                    auto val = cache.get(key);
                    // Value might have been evicted by other threads
                    // but if present, must be correct
                    if (val.has_value()) {
                        assert(val.value() == key * 2);
                    }
                    if (i % 10 == 0) {
                        cache.erase(key - 1);
                    }
                }
            });
        }

        for (auto& th : threads) th.join();

        // Cache should never exceed capacity
        assert(cache.size() <= 100);
    }

    // --- Test 7: Concurrent read consistency under high contention ---
    {
        LRUCache<int, int> cache(50);
        constexpr int numThreads = 4;
        constexpr int sharedKeys = 20;

        // Pre-fill
        for (int i = 0; i < sharedKeys; ++i) {
            cache.put(i, i * 10);
        }

        std::atomic<int> successes{0};
        std::vector<std::thread> threads;
        threads.reserve(numThreads);

        for (int t = 0; t < numThreads; ++t) {
            threads.emplace_back([&cache, t, &successes]() {
                for (int i = 0; i < 500; ++i) {
                    int key = i % sharedKeys;
                    auto val = cache.get(key);
                    if (val.has_value()) {
                        assert(val.value() == key * 10);
                        successes++;
                    }
                    if (i % 50 == 0) {
                        cache.put(key, key * 10);  // refresh
                    }
                }
            });
        }

        for (auto& th : threads) th.join();
        assert(successes > 0);
        assert(cache.size() <= 50);
    }

    // --- Test 8: Eviction after repeated access patterns ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 1); cache.put(2, 2); cache.put(3, 3);
        // Access order: 2, 1 => MRU->LRU = 1,2,3
        cache.get(2);
        cache.get(1);
        // Evict 3 (LRU)
        cache.put(4, 4);
        assert(!cache.get(3).has_value());
        assert(cache.get(1).has_value());
        assert(cache.get(2).has_value());
        assert(cache.get(4).has_value());
    }

    std::printf("All LRU cache tests passed!\n");
    return 0;
}
