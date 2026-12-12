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
    explicit LRUCache(std::size_t cap) : capacity_(cap) {}

    std::optional<V> get(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        items_.splice(items_.begin(), items_, it->second.node_iter);
        return it->second.value;
    }

    void put(const K& key, const V& val) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing key's value
            it->second.value = val;
            items_.splice(items_.begin(), items_, it->second.node_iter);
            return;
        }
        if (items_.size() >= capacity_) {
            // Evict least recently used (back of list)
            auto& back = items_.back();
            map_.erase(back.first);
            items_.pop_back();
        }
        items_.emplace_front(key, val);
        map_[key] = Entry{items_.begin(), val};
    }

    bool erase(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second.node_iter);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock lock(mu_);
        return map_.size();
    }

private:
    struct Entry {
        typename std::list<std::pair<K, V>>::iterator node_iter;
        V value;
    };
    std::size_t capacity_;
    mutable std::shared_mutex mu_;
    std::list<std::pair<K, V>> items_; // front = MRU, back = LRU
    std::unordered_map<K, Entry> map_;
};

int main() {
    // --- Basic put/get ---
    {
        LRUCache<int, std::string> cache(3);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(3, "three");
        assert(cache.get(1).value() == "one");
        assert(cache.get(2).value() == "two");
        assert(cache.get(3).value() == "three");
        assert(!cache.get(99).has_value());
    }

    // --- Eviction order ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        // Access 1 to make 2 the LRU
        cache.get(1);
        // Insert 4, should evict 2 (LRU)
        cache.put(4, 40);
        assert(!cache.get(2).has_value());  // evicted
        assert(cache.get(1).has_value());
        assert(cache.get(3).has_value());
        assert(cache.get(4).has_value());
        assert(cache.size() == 3);
    }

    // --- Update existing key does not evict ---
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 100);
        cache.put(2, 200);
        // Update key 1 (should not increase size or evict)
        cache.put(1, 999);
        assert(cache.size() == 2);
        assert(cache.get(1).value() == 999);
        assert(cache.get(2).value() == 200);
    }

    // --- Update existing key refreshes recency ---
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.get(1);       // 1 is MRU, 2 is LRU
        cache.put(1, 10);   // update makes 1 MRU again, 2 still LRU
        cache.put(3, 3);    // should evict 2
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 3);
    }

    // --- Erase ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2));
        assert(!cache.get(2).has_value());
        assert(!cache.erase(2)); // double erase returns false
        assert(cache.size() == 2);
        assert(cache.get(1).has_value());
        assert(cache.get(3).has_value());
    }

    // --- Capacity 1 edge case ---
    {
        LRUCache<int, int> cache(1);
        cache.put(1, 1);
        assert(cache.get(1).value() == 1);
        cache.put(2, 2);
        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == 2);
        assert(cache.size() == 1);
    }

    // --- Concurrent access from 4 threads ---
    {
        LRUCache<int, int> cache(50);
        // Pre-populate
        for (int i = 0; i < 50; ++i) cache.put(i, i * 10);

        std::thread threads[4];
        for (int t = 0; t < 4; ++t) {
            threads[t] = std::thread([&cache, t]() {
                for (int i = 0; i < 200; ++i) {
                    int key = (t * 200 + i) % 100;
                    cache.put(key, key + t);
                    cache.get(key);
                    if (i % 7 == 0) cache.erase(key);
                }
            });
        }
        for (auto& th : threads) th.join();
        // Just verify no crash and size <= capacity
        assert(cache.size() <= 50);
    }

    // --- String keys ---
    {
        LRUCache<std::string, int> cache(2);
        cache.put("alpha", 1);
        cache.put("beta", 2);
        cache.get("alpha");
        cache.put("gamma", 3);
        assert(!cache.get("beta").has_value());
        assert(cache.get("alpha").value() == 1);
        assert(cache.get("gamma").value() == 3);
    }

    return 0;
}
