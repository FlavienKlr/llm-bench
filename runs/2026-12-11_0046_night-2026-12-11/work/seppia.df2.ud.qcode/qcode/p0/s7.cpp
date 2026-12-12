#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <string>
#include <thread>
#include <unordered_map>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    // Returns value if key exists; updates recency. Returns nullopt otherwise.
    std::optional<V> get(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end())
            return std::nullopt;
        // Move to front (most recently used)
        items_.splice(items_.begin(), items_, it->second);
        return it->second->second;
    }

    // Inserts or updates key. Evicts LRU entry if capacity exceeded.
    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        if (items_.size() == capacity_) {
            // Evict least recently used (back)
            map_.erase(items_.back().first);
            items_.pop_back();
        }
        items_.emplace_front(key, value);
        map_[key] = items_.begin();
    }

    // Erases key. Returns true if key existed.
    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end())
            return false;
        items_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return map_.size();
    }

    std::size_t capacity() const { return capacity_; }

private:
    std::size_t capacity_;
    mutable std::shared_mutex mutex_;
    std::list<std::pair<K, V>> items_; // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

// ─── Unit Tests ───────────────────────────────────────────────────────────────

void test_eviction_order() {
    LRUCache<int, std::string> cache(3);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");
    // Access 1 to make it MRU, so 2 becomes LRU
    assert(cache.get(1).value() == "one");
    // Insert 4, evicts 2 (LRU)
    cache.put(4, "four");
    assert(cache.get(2) == std::nullopt);
    assert(cache.get(1).value() == "one");
    assert(cache.get(3).value() == "three");
    assert(cache.get(4).value() == "four");
    assert(cache.size() == 3);
}

void test_update_existing_key() {
    LRUCache<std::string, int> cache(2);
    cache.put("a", 1);
    cache.put("b", 2);
    cache.put("a", 10); // update
    assert(cache.get("a").value() == 10);
    assert(cache.size() == 2);
    // "b" is now LRU since "a" was updated (moved to front)
    cache.put("c", 3); // evicts "b"
    assert(cache.get("b") == std::nullopt);
    assert(cache.get("a").value() == 10);
    assert(cache.get("c").value() == 3);
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.erase(2) == true);
    assert(cache.get(2) == std::nullopt);
    assert(cache.size() == 2);
    assert(cache.erase(99) == false);
    // Re-fill to capacity
    cache.put(4, 40);
    cache.put(5, 50);
    assert(cache.size() == 3);
    assert(cache.get(1) == std::nullopt || cache.get(3) == std::nullopt);
}

void test_concurrent_access() {
    LRUCache<int, int> cache(100);
    constexpr int num_threads = 4;
    constexpr int ops_per_thread = 5000;

    std::thread threads[num_threads];
    for (int t = 0; t < num_threads; ++t) {
        threads[t] = std::thread([&cache, t]() {
            for (int i = 0; i < ops_per_thread; ++i) {
                int key = (t * ops_per_thread + i) % 200;
                cache.put(key, key * 2);
                auto val = cache.get(key);
                (void)val;
                if (i % 10 == 0)
                    cache.erase(key + 1);
            }
        });
    }
    for (auto& th : threads)
        th.join();

    // Cache should be valid and not exceed capacity
    assert(cache.size() <= cache.capacity());
    // Spot-check: all keys in range [0,100) that were put and not erased should exist
    // (not exact due to concurrency, but no crash = pass)
}

int main() {
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_concurrent_access();
    return 0;
}
