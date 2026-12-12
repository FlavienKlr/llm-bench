#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <cassert>
#include <string>
#include <thread>
#include <random>
#include <vector>
#include <algorithm>

template<typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        cache_.splice(cache_.begin(), cache_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing key, move to front
            it->second->second = value;
            cache_.splice(cache_.begin(), cache_, it->second);
            return;
        }
        if (cache_.size() >= capacity_) {
            // Evict least recently used (back of list)
            auto last = cache_.back();
            map_.erase(last.first);
            cache_.pop_back();
        }
        cache_.push_front({key, value});
        map_[key] = cache_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        cache_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return cache_.size();
    }

private:
    std::size_t capacity_;
    std::mutex mutable mutex_;
    std::list<std::pair<K, V>> cache_; // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

// Helper: check if key exists via get
template<typename K, typename V>
bool contains(LRUCache<K, V>& cache, const K& key) {
    return cache.get(key).has_value();
}

int main() {
    // --- Test 1: Basic put and get ---
    {
        LRUCache<int, std::string> cache(2);
        cache.put(1, "one");
        cache.put(2, "two");
        assert(cache.get(1) == "one");
        assert(cache.get(2) == "two");
        assert(!cache.get(3).has_value());
    }

    // --- Test 2: Eviction order ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(3, 300);
        // Access 1 to make it recently used, then insert 4 evicts 2
        assert(cache.get(1) == 100);
        cache.put(4, 400);
        assert(!contains(cache, 2));  // evicted (was LRU)
        assert(contains(cache, 1));   // still present
        assert(contains(cache, 3));
        assert(contains(cache, 4));
    }

    // --- Test 3: Update existing key ---
    {
        LRUCache<std::string, int> cache(2);
        cache.put("a", 1);
        cache.put("b", 2);
        cache.put("a", 10); // update
        assert(cache.get("a") == 10);
        // "a" is now MRU, "b" is LRU; inserting "c" evicts "b"
        cache.put("c", 3);
        assert(!contains(cache, "b"));
        assert(cache.get("a") == 10);
        assert(cache.get("c") == 3);
    }

    // --- Test 4: Erase ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.put(3, 3);
        assert(cache.erase(2));
        assert(!contains(cache, 2));
        assert(!cache.erase(2)); // already erased
        assert(cache.size() == 2);
        // After erase, inserting more should still work
        cache.put(4, 4);
        cache.put(5, 5);
        assert(cache.size() == 3);
        // Evicts 1 (LRU after erasing 2)
        assert(!contains(cache, 1));
    }

    // --- Test 5: Concurrent access from 4 threads ---
    {
        LRUCache<int, int> cache(50);
        constexpr int NUM_KEYS = 100;
        constexpr int OPS_PER_THREAD = 500;

        // Pre-populate
        for (int i = 0; i < NUM_KEYS; ++i) cache.put(i, i * 10);

        auto worker = [&](int id) {
            std::mt19937 rng(id);
            for (int op = 0; op < OPS_PER_THREAD; ++op) {
                int key = rng() % NUM_KEYS;
                switch (rng() % 3) {
                    case 0: {
                        auto val = cache.get(key);
                        if (val) assert(*val >= 0);
                        break;
                    }
                    case 1:
                        cache.put(key, key * 10);
                        break;
                    case 2:
                        cache.erase(key);
                        break;
                }
            }
        };

        std::vector<std::thread> threads;
        for (int i = 0; i < 4; ++i) threads.emplace_back(worker, i);
        for (auto& t : threads) t.join();

        // Sanity: size never exceeds capacity
        assert(cache.size() <= 50);
    }

    return 0;
}
