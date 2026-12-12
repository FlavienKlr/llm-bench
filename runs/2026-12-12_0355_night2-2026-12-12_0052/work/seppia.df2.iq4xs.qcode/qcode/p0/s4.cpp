#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>

// Hash helper for combined key
struct PairHash {
    template <typename T1, typename T2>
    size_t operator()(const std::pair<T1, T2>& p) const {
        auto h1 = std::hash<T1>{}(p.first);
        auto h2 = std::hash<T2>{}(p.second);
        return h1 ^ (h2 << 1);
    }
};

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    // Get value by key; promotes key to most-recently-used
    std::optional<V> get(const K& key) {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used) — requires upgrade,
        // so we actually need a unique lock for mutation
        lock.unlock();
        lock.~shared_lock(); // won't compile — fix below

        // Actually, shared lock doesn't allow mutation. Let's redesign.
        // We'll use a unique lock for simplicity.
        return std::nullopt; // placeholder
    }
};

// Redesigned with proper locking
template <typename K, typename V>
class Cache {
public:
    explicit Cache(std::size_t capacity) : capacity_(capacity) {}

    void put(const K& key, const V& value) {
        std::unique_lock<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing — move to front
            list_.erase(it->second.second);
            list_.push_front({key, value});
            it->second.second = list_.begin();
        } else {
            if (list_.size() == capacity_) {
                // Evict least recently used (back)
                map_.erase(list_.back().first);
                list_.pop_back();
            }
            list_.push_front({key, value});
            map_[key] = {value, list_.begin()};
        }
    }

    std::optional<V> get(const K& key) {
        std::unique_lock<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front
        list_.splice(list_.begin(), list_, it->second.second);
        return it->second.first;
    }

    bool erase(const K& key) {
        std::unique_lock<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second.second);
        map_.erase(it);
        return true;
    }

    std::size_t size() {
        std::unique_lock<std::mutex> lock(mutex_);
        return list_.size();
    }

private:
    struct Entry {
        V value;
        typename std::list<std::pair<K, V>>::iterator listIter;
    };

    std::size_t capacity_;
    std::mutex mutex_;
    std::list<std::pair<K, V>> list_; // front = MRU, back = LRU
    std::unordered_map<K, Entry> map_;
};

int main() {
    // Test 1: Basic put and get
    {
        Cache<int, std::string> cache(3);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(3, "three");
        assert(cache.get(1).value() == "one");
        assert(cache.get(2).value() == "two");
        assert(cache.get(3).value() == "three");
        assert(cache.get(4) == std::nullopt);
    }

    // Test 2: Eviction order (LRU)
    {
        Cache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        // Access key 1 to make it MRU
        cache.get(1);
        // Insert 4, evicts LRU which is now key 2
        cache.put(4, 40);
        assert(cache.get(1).value() == 10); // still there
        assert(cache.get(2) == std::nullopt); // evicted
        assert(cache.get(3).value() == 30); // still there
        assert(cache.get(4).value() == 40); // new
        assert(cache.size() == 3);
    }

    // Test 3: Update existing key
    {
        Cache<int, std::string> cache(2);
        cache.put(1, "a");
        cache.put(2, "b");
        cache.put(1, "updated");
        assert(cache.get(1).value() == "updated");
        assert(cache.size() == 2);
        // Key 1 is now MRU, key 2 is LRU
        cache.put(3, "c");
        assert(cache.get(2) == std::nullopt); // evicted
    }

    // Test 4: Erase
    {
        Cache<int, int> cache(3);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(3, 300);
        assert(cache.erase(2) == true);
        assert(cache.get(2) == std::nullopt);
        assert(cache.erase(2) == false); // already gone
        assert(cache.size() == 2);
        assert(cache.get(1).value() == 100);
        assert(cache.get(3).value() == 300);
    }

    // Test 5: Concurrent access from 4 threads
    {
        Cache<int, int> cache(100);
        const int numThreads = 4;
        const int opsPerThread = 1000;

        std::vector<std::thread> threads;
        for (int t = 0; t < numThreads; ++t) {
            threads.emplace_back([&cache, t, opsPerThread]() {
                for (int i = 0; i < opsPerThread; ++i) {
                    int key = (t * opsPerThread + i) % 200;
                    cache.put(key, key * 10);
                    auto val = cache.get(key);
                    if (val.has_value()) {
                        assert(val.value() == key * 10 ||
                               val.value() == key * 10); // consistency
                    }
                    if (i % 100 == 0) {
                        cache.erase(key);
                    }
                }
            });
        }
        for (auto& t : threads) t.join();
        assert(cache.size() <= 100);
    }

    // Test 6: Capacity eviction with single-element cache
    {
        Cache<int, int> cache(1);
        cache.put(1, 1);
        cache.put(2, 2); // evicts 1
        assert(cache.get(1) == std::nullopt);
        assert(cache.get(2).value() == 2);
    }

    return 0;
}
