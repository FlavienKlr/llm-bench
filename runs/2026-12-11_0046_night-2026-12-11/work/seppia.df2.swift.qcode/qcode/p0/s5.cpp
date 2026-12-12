#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <cassert>
#include <thread>
#include <string>
#include <vector>
#include <sstream>

template<typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        items_.splice(items_.begin(), items_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        if (items_.size() >= capacity_) {
            auto last = items_.back();
            map_.erase(last.first);
            items_.pop_back();
        }
        items_.push_front({key, value});
        map_[key] = items_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second);
        map_.erase(it);
        return true;
    }

    size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return items_.size();
    }

private:
    size_t capacity_;
    std::mutex mutable mutex_;
    std::list<std::pair<K, V>> items_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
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

    // Test 2: Eviction order — least recently used is evicted
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(3, 300);
        // Access key 1 to make it recently used
        cache.get(1);
        // Now key 2 is LRU; inserting 4 should evict key 2
        cache.put(4, 400);
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 100);
        assert(cache.get(3).value() == 300);
        assert(cache.get(4).value() == 400);
    }

    // Test 3: Update existing key
    {
        LRUCache<int, std::string> cache(2);
        cache.put(1, "old");
        cache.put(2, "two");
        cache.put(1, "updated");
        assert(cache.get(1).value() == "updated");
        assert(cache.size() == 2);
        // Key 2 should still be present; key 1 was updated (now MRU)
        cache.put(3, "three");
        // Evicting key 2 since key 1 was recently updated
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == "updated");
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
        assert(cache.erase(99) == false);
        assert(cache.size() == 2);
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
    }

    // Test 5: Capacity eviction chain
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.put(3, 3); // evicts 1
        assert(!cache.get(1).has_value());
        cache.put(4, 4); // evicts 2
        assert(!cache.get(2).has_value());
        assert(cache.size() == 2);
    }

    // Test 6: Concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        std::vector<std::thread> threads;
        std::atomic<bool> start{false};

        for (int t = 0; t < 4; ++t) {
            threads.emplace_back([&cache, t, &start]() {
                while (!start.load()) {} // spin-wait for synchronized start
                for (int i = 0; i < 1000; ++i) {
                    int key = (t * 1000 + i) % 80;
                    cache.put(key, i);
                    auto val = cache.get(key);
                    // Just exercise the API; no strict value assertion
                    // due to concurrent modifications
                    (void)val;
                    if (i % 3 == 0) cache.erase(key);
                }
            });
        }
        start.store(true);
        for (auto& th : threads) th.join();
        // If no crash/deadlock, concurrency test passes
        assert(true);
    }

    return 0;
}
