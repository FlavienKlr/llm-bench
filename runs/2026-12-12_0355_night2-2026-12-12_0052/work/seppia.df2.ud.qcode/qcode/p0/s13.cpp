#include <cassert>
#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        order_.splice(order_.begin(), order_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing key
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (order_.size() >= capacity_) {
            // Evict least recently used (back of list)
            map_.erase(order_.back().first);
            order_.pop_back();
        }
        order_.push_front({key, value});
        map_[key] = order_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() {
        std::lock_guard<std::mutex> lock(mtx_);
        return map_.size();
    }

private:
    std::size_t capacity_;
    std::mutex mtx_;
    std::list<std::pair<K, V>> order_; // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // --- Test eviction order ---
    {
        LRUCache<int, std::string> cache(3);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(3, "three");
        // Access 1 to make it MRU, order becomes 1,3,2
        assert(cache.get(1).value() == "one");
        // Insert 4 evicts LRU which is 2
        cache.put(4, "four");
        assert(cache.get(2) == std::nullopt);
        assert(cache.get(1).value() == "one");
        assert(cache.get(3).value() == "three");
        assert(cache.get(4).value() == "four");
        assert(cache.size() == 3);
    }

    // --- Test update of existing key ---
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(1, 100); // update, no eviction
        assert(cache.size() == 2);
        assert(cache.get(1).value() == 100);
        assert(cache.get(2).value() == 20);
    }

    // --- Test erase ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.put(3, 3);
        assert(cache.erase(2) == true);
        assert(cache.get(2) == std::nullopt);
        assert(cache.size() == 2);
        assert(cache.erase(99) == false);
        // After erase, inserting should still work
        cache.put(4, 4);
        assert(cache.size() == 3);
        assert(cache.get(4).value() == 4);
    }

    // --- Test eviction with update promoting key ---
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.get(1);       // 1 becomes MRU, LRU is 2
        cache.put(3, 3);    // evicts 2
        assert(cache.get(2) == std::nullopt);
        assert(cache.get(1).value() == 1);
        assert(cache.get(3).value() == 3);
    }

    // --- Concurrent access from 4 threads ---
    {
        LRUCache<int, int> cache(50);
        constexpr int kNumThreads = 4;
        constexpr int kOps = 5000;

        // Pre-populate some keys
        for (int i = 0; i < 20; ++i) {
            cache.put(i, i * 10);
        }

        std::vector<std::thread> threads;
        threads.reserve(kNumThreads);

        for (int t = 0; t < kNumThreads; ++t) {
            threads.emplace_back([&cache, t]() {
                for (int i = 0; i < kOps; ++i) {
                    int key = (t * kOps + i) % 100;
                    if (i % 3 == 0) {
                        cache.put(key, key * 2 + t);
                    } else if (i % 3 == 1) {
                        cache.get(key);
                    } else {
                        cache.erase(key);
                    }
                }
            });
        }

        for (auto& th : threads) th.join();

        // Cache should still be consistent
        assert(cache.size() <= 50);
    }

    return 0;
}
