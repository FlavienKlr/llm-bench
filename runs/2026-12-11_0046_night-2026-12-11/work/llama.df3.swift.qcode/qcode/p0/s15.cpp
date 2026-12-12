#include <list>
#include <unordered_map>
#include <optional>
#include <mutex>
#include <cassert>
#include <string>
#include <thread>
#include <random>

template <typename K, typename V>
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

private:
    std::size_t capacity_;
    std::mutex mtx_;
    std::list<std::pair<K, V>> items_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Test basic get/put
    {
        LRUCache<int, std::string> cache(3);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(3, "three");
        assert(cache.get(1).value() == "one");
        assert(cache.get(2).value() == "two");
        assert(cache.get(3).value() == "three");
    }

    // Test eviction order: accessing 1 then inserting 4 should evict 2
    {
        LRUCache<int, std::string> cache(3);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(3, "three");
        cache.get(1);        // 1 becomes most recently used
        cache.put(4, "four"); // evicts 2 (least recently used)
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == "one");
        assert(cache.get(3).value() == "three");
        assert(cache.get(4).value() == "four");
        assert(cache.size() == 3);
    }

    // Test update existing key
    {
        LRUCache<int, std::string> cache(2);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(1, "updated");
        assert(cache.get(1).value() == "updated");
        assert(cache.get(2).value() == "two");
        assert(cache.size() == 2);
    }

    // Test erase
    {
        LRUCache<int, std::string> cache(3);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(3, "three");
        assert(cache.erase(2) == true);
        assert(cache.erase(2) == false);
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == "one");
        assert(cache.get(3).value() == "three");
        assert(cache.size() == 2);
    }

    // Test eviction of least-recently-put when no gets performed
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30); // evicts 1
        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == 20);
        assert(cache.get(3).value() == 30);
    }

    // Concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        constexpr int numThreads = 4;
        constexpr int opsPerThread = 1000;

        std::vector<std::thread> threads;
        threads.reserve(numThreads);

        for (int t = 0; t < numThreads; ++t) {
            threads.emplace_back([&cache, t]() {
                std::mt19937 rng(static_cast<unsigned>(t));
                for (int i = 0; i < opsPerThread; ++i) {
                    int key = rng() % 200;
                    if (rng() % 3 == 0) {
                        cache.erase(key);
                    } else if (rng() % 2 == 0) {
                        cache.get(key);
                    } else {
                        cache.put(key, key * static_cast<int>(rng() % 100));
                    }
                }
            });
        }

        for (auto& th : threads) th.join();
        // After concurrent ops, cache should be consistent
        assert(cache.size() <= 50);
    }

    return 0;
}
