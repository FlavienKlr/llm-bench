#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <cassert>
#include <string>
#include <thread>
#include <vector>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        lst_.splice(lst_.begin(), lst_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            lst_.splice(lst_.begin(), lst_, it->second);
            return;
        }
        if (lst_.size() >= capacity_) {
            auto& back = lst_.back();
            map_.erase(back.first);
            lst_.pop_back();
        }
        lst_.emplace_front(key, value);
        map_[key] = lst_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        lst_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mu_);
        return lst_.size();
    }

private:
    std::size_t capacity_;
    mutable std::mutex mu_;
    std::list<std::pair<K, V>> lst_; // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Test 1: Basic put/get
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.get(1).value() == 10);
        assert(cache.get(2).value() == 20);
        assert(cache.get(3).value() == 30);
    }

    // Test 2: Eviction order (LRU evicted)
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        // Access 1 to make it MRU; now 2 is LRU
        cache.get(1);
        // Insert 4, should evict 2 (LRU)
        cache.put(4, 40);
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
        assert(cache.get(4).value() == 40);
        assert(cache.size() == 3);
    }

    // Test 3: Update existing key
    {
        LRUCache<std::string, int> cache(2);
        cache.put("a", 1);
        cache.put("b", 2);
        cache.put("a", 100); // update
        assert(cache.get("a").value() == 100);
        assert(cache.size() == 2);
        // "b" is now LRU after "a" was accessed via update
        cache.put("c", 3); // should evict "b"
        assert(!cache.get("b").has_value());
        assert(cache.get("a").value() == 100);
        assert(cache.get("c").value() == 3);
    }

    // Test 4: Erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.put(3, 3);
        assert(cache.erase(2) == true);
        assert(!cache.get(2).has_value());
        assert(cache.erase(2) == false);
        assert(cache.size() == 2);
        assert(cache.get(1).value() == 1);
        assert(cache.get(3).value() == 3);
    }

    // Test 5: Capacity eviction when full
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.put(3, 3); // evicts 1
        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == 2);
        assert(cache.get(3).value() == 3);
    }

    // Test 6: Concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        std::vector<std::thread> threads;
        for (int t = 0; t < 4; ++t) {
            threads.emplace_back([&cache, t]() {
                for (int i = 0; i < 200; ++i) {
                    int key = (t * 200 + i) % 100;
                    cache.put(key, i);
                    cache.get(key);
                    if (i % 10 == 0) cache.erase(key);
                }
            });
        }
        for (auto& th : threads) th.join();
        // No assertion on content since concurrent interleaving is nondeterministic,
        // but no crashes or data races occurred.
        assert(cache.size() <= 50);
    }

    return 0;
}
