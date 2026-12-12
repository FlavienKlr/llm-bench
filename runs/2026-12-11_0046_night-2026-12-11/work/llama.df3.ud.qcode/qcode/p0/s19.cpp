#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <iostream>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        items_.splice(items_.begin(), items_, it->second.itNode);
        return it->second.value;
    }

    void put(const K& key, const V& value) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing
            it->second.value = value;
            items_.splice(items_.begin(), items_, it->second.itNode);
            return;
        }
        if (items_.size() >= capacity_) {
            // Evict least recently used (back of list)
            auto& back = items_.back();
            map_.erase(back.first);
            items_.pop_back();
        }
        items_.push_front({key, value});
        map_[key] = Entry{value, items_.begin()};
    }

    bool erase(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second.itNode);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock lock(mu_);
        return map_.size();
    }

    bool contains(const K& key) {
        std::shared_lock lock(mu_);
        return map_.find(key) != map_.end();
    }

private:
    struct Entry {
        V value;
        typename std::list<std::pair<K, V>>::iterator itNode;
    };

    std::size_t capacity_;
    mutable std::shared_mutex mu_;
    std::list<std::pair<K, V>> items_;  // front = MRU, back = LRU
    std::unordered_map<K, Entry> map_;
};

int main() {
    // Test basic put and get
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

    // Test eviction order (LRU evicted)
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(3, 300);

        // Access 1 to make it MRU, so 2 is now LRU
        cache.get(1);
        // Insert 4, should evict 2 (LRU)
        cache.put(4, 400);

        assert(!cache.get(2).has_value());       // evicted
        assert(cache.get(1).value() == 100);     // still present
        assert(cache.get(3).value() == 300);     // still present
        assert(cache.get(4).value() == 400);     // newly added
    }

    // Test capacity-1 eviction
    {
        LRUCache<int, int> cache(1);
        cache.put(1, 10);
        cache.put(2, 20);  // evicts 1

        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == 20);
    }

    // Test update of existing key
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(1, 99);  // update existing

        assert(cache.size() == 2);
        assert(cache.get(1).value() == 99);

        // Updating 1 makes it MRU, so 2 is LRU
        cache.put(3, 30);
        cache.put(4, 40);  // should evict 2
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 99);
    }

    // Test erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);

        assert(cache.erase(2) == true);
        assert(cache.erase(2) == false);  // already erased
        assert(!cache.get(2).has_value());
        assert(cache.size() == 2);
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
    }

    // Test eviction after erase frees space
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.erase(1);
        cache.put(3, 3);  // should NOT evict anything
        cache.put(4, 4);  // should evict 2
        assert(cache.size() == 2);
        assert(!cache.get(2).has_value());
        assert(cache.get(3).value() == 3);
        assert(cache.get(4).value() == 4);
    }

    // Test concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        constexpr int numThreads = 4;
        constexpr int numOps = 1000;

        // Pre-populate
        for (int i = 0; i < 50; ++i) {
            cache.put(i, i * 10);
        }

        std::vector<std::thread> threads;
        for (int t = 0; t < numThreads; ++t) {
            threads.emplace_back([&cache, t]() {
                for (int i = 0; i < numOps; ++i) {
                    int key = (t * numOps + i) % 200;
                    if (i % 3 == 0) {
                        cache.put(key, key + t);
                    } else if (i % 3 == 1) {
                        cache.get(key);
                    } else {
                        cache.erase(key);
                    }
                }
            });
        }

        for (auto& th : threads) {
            th.join();
        }

        // Cache should never exceed capacity
        assert(cache.size() <= 50);
    }

    // Test with string keys
    {
        LRUCache<std::string, int> cache(2);
        cache.put("alpha", 1);
        cache.put("beta", 2);
        cache.get("alpha");       // alpha becomes MRU
        cache.put("gamma", 3);    // evicts beta (LRU)

        assert(cache.get("alpha").value() == 1);
        assert(!cache.get("beta").has_value());
        assert(cache.get("gamma").value() == 3);
    }

    std::cout << "All LRU cache tests passed." << std::endl;
    return 0;
}
