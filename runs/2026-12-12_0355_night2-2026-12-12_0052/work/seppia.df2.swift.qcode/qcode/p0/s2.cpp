#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <cassert>
#include <thread>
#include <string>

template<typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(size_t cap) : capacity_(cap) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        list_.splice(list_.begin(), list_, it->second.second);
        return it->second.first;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second.first = value;
            list_.splice(list_.begin(), list_, it->second.second);
            return;
        }
        if (map_.size() >= capacity_) {
            auto& back = list_.back();
            map_.erase(back);
            list_.pop_back();
        }
        list_.push_front(key);
        map_[key] = {value, list_.begin()};
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second.second);
        map_.erase(it);
        return true;
    }

    size_t size() const {
        std::lock_guard<std::mutex> lock(mu_);
        return map_.size();
    }

private:
    size_t capacity_;
    mutable std::mutex mu_;
    std::list<K> list_;
    std::unordered_map<K, std::pair<V, typename std::list<K>::iterator>> map_;
};

int main() {
    // Test 1: Basic put and get
    {
        LRUCache<int, std::string> cache(3);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(3, "three");
        assert(cache.get(1).value() == "one");
        assert(cache.get(2).value() == "two");
        assert(cache.get(3).value() == "three");
        assert(!cache.get(4).has_value());
    }

    // Test 2: Eviction order (LRU evicts least recently used)
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        cache.get(1);          // 1 becomes most recently used; order: 1,3,2
        cache.put(4, 40);      // evicts 2 (LRU); cache: 1,3,4
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
        assert(cache.get(4).value() == 40);
    }

    // Test 3: Update existing key doesn't increase size, updates value
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(1, 999);     // update, not insert
        assert(cache.size() == 2);
        assert(cache.get(1).value() == 999);
        assert(cache.get(2).value() == 200);
    }

    // Test 4: Update existing key refreshes recency
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.put(1, 10);      // update makes 1 MRU; order: 1,2
        cache.put(3, 3);       // evicts 2 (LRU)
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 3);
    }

    // Test 5: Erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2));
        assert(!cache.get(2).has_value());
        assert(cache.size() == 2);
        assert(!cache.erase(2));  // double erase returns false
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
    }

    // Test 6: Erase then re-insert
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.erase(1);
        cache.put(1, 100);
        assert(cache.size() == 2);
        assert(cache.get(1).value() == 100);
    }

    // Test 7: Concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        constexpr int num_threads = 4;
        constexpr int ops_per_thread = 5000;
        std::thread threads[num_threads];

        for (int t = 0; t < num_threads; ++t) {
            threads[t] = std::thread([&cache, t]() {
                for (int i = 0; i < ops_per_thread; ++i) {
                    int key = (t * ops_per_thread + i) % 200;
                    if (i % 3 == 0) {
                        cache.put(key, key * 10 + t);
                    } else if (i % 3 == 1) {
                        cache.get(key);
                    } else {
                        cache.erase(key);
                    }
                }
            });
        }
        for (auto& th : threads) th.join();
        assert(cache.size() <= 50);
    }

    // Test 8: Capacity of 1
    {
        LRUCache<int, int> cache(1);
        cache.put(1, 1);
        cache.put(2, 2);  // evicts 1
        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == 2);
    }

    return 0;
}
