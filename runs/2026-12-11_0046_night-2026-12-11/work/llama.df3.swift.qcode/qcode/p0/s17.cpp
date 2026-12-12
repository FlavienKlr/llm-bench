#include <cassert>
#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <thread>
#include <string>
#include <iostream>
#include <sstream>

template<typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        items_.splice(items_.begin(), items_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        if (items_.size() >= capacity_) {
            auto& back = items_.back();
            map_.erase(back.first);
            items_.pop_back();
        }
        items_.emplace_front(key, value);
        map_[key] = items_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mtx_);
        return map_.size();
    }

    // Returns keys from most-recently-used to least-recently-used
    std::vector<K> keys() const {
        std::lock_guard<std::mutex> lock(mtx_);
        std::vector<K> result;
        result.reserve(items_.size());
        for (auto& [k, v] : items_) result.push_back(k);
        return result;
    }

private:
    std::size_t capacity_;
    mutable std::mutex mtx_;
    std::list<std::pair<K, V>> items_; // front = MRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // --- Test eviction order ---
    {
        LRUCache<int, std::string> cache(3);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(3, "three");
        // Access 1 to make it MRU, then inserting 4 evicts 2 (LRU)
        cache.get(1);
        cache.put(4, "four");
        assert(cache.get(2) == std::nullopt);
        assert(cache.get(1).value() == "one");
        assert(cache.get(3).value() == "three");
        assert(cache.get(4).value() == "four");
        assert(cache.size() == 3);
        std::cout << "Test eviction order: PASSED\n";
    }

    // --- Test update existing key ---
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(1, 100); // update
        assert(cache.get(1).value() == 100);
        assert(cache.size() == 2);
        // 2 should still be present (1 became MRU, not evicted)
        assert(cache.get(2).value() == 20);
        std::cout << "Test update existing key: PASSED\n";
    }

    // --- Test erase ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.put(3, 3);
        assert(cache.erase(2) == true);
        assert(cache.get(2) == std::nullopt);
        assert(cache.erase(2) == false); // already erased
        assert(cache.size() == 2);
        assert(cache.get(1).value() == 1);
        assert(cache.get(3).value() == 3);
        std::cout << "Test erase: PASSED\n";
    }

    // --- Test eviction promotes on get ---
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.get(1);       // 1 becomes MRU
        cache.put(3, 3);    // evicts 2 (LRU)
        assert(cache.get(1).value() == 1);
        assert(cache.get(2) == std::nullopt);
        assert(cache.get(3).value() == 3);
        std::cout << "Test get promotes: PASSED\n";
    }

    // --- Test eviction promotes on put (update) ---
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.put(1, 11);   // 1 becomes MRU
        cache.put(3, 3);    // evicts 2
        assert(cache.get(2) == std::nullopt);
        assert(cache.get(1).value() == 11);
        assert(cache.get(3).value() == 3);
        std::cout << "Test put promotes: PASSED\n";
    }

    // --- Test capacity 1 ---
    {
        LRUCache<int, int> cache(1);
        cache.put(1, 1);
        assert(cache.get(1).value() == 1);
        cache.put(2, 2);
        assert(cache.get(1) == std::nullopt);
        assert(cache.get(2).value() == 2);
        std::cout << "Test capacity 1: PASSED\n";
    }

    // --- Concurrent access from 4 threads ---
    {
        LRUCache<int, int> cache(50);
        constexpr int num_threads = 4;
        constexpr int ops_per_thread = 10000;
        std::atomic<int> errors{0};

        std::thread workers[num_threads];
        for (int t = 0; t < num_threads; ++t) {
            workers[t] = std::thread([&cache, t, &errors]() {
                for (int i = 0; i < ops_per_thread; ++i) {
                    int key = (t * ops_per_thread + i) % 100;
                    if (i % 3 == 0) {
                        cache.put(key, key * 10);
                    } else if (i % 3 == 1) {
                        auto val = cache.get(key);
                        if (val.has_value() && val.value() != key * 10) {
                            errors.fetch_add(1);
                        }
                    } else {
                        cache.erase(key);
                    }
                }
            });
        }
        for (int t = 0; t < num_threads; ++t) workers[t].join();
        assert(errors.load() == 0);
        assert(cache.size() <= 50);
        std::cout << "Test concurrent access: PASSED\n";
    }

    std::cout << "All tests passed.\n";
    return 0;
}
