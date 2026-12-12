#include <cassert>
#include <list>
#include <optional>
#include <shared_mutex>
#include <thread>
#include <unordered_map>
#include <vector>
#include <string>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    // Retrieve value; marks key as most-recently-used.
    std::optional<V> get(const K& key) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        list_.splice(list_.begin(), list_, it->second);
        return it->second->second;
    }

    // Insert or update key; evicts LRU entry if capacity exceeded.
    void put(const K& key, const V& value) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing value and move to front
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        // Evict if at capacity
        if (list_.size() >= capacity_) {
            auto& back = list_.back();
            map_.erase(back.first);
            list_.pop_back();
        }
        list_.push_front({key, value});
        map_[key] = list_.begin();
    }

    // Remove a key; returns true if key existed.
    bool erase(const K& key) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock lock(mutex_);
        return map_.size();
    }

private:
    std::size_t capacity_;
    std::shared_mutex mutex_;
    std::list<std::pair<K, V>> list_;  // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

// ─── Unit Tests ───────────────────────────────────────────────────────────────

void test_eviction_order() {
    LRUCache<int, int> cache(3);
    cache.put(1, 100);
    cache.put(2, 200);
    cache.put(3, 300);
    // Access 1 to make 2 the LRU
    assert(cache.get(1).value() == 100);
    // Insert 4, evicts 2
    cache.put(4, 400);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 100);
    assert(cache.get(3).value() == 300);
    assert(cache.get(4).value() == 400);
    assert(cache.size() == 3);
}

void test_update_existing_key() {
    LRUCache<int, std::string> cache(2);
    cache.put(1, "a");
    cache.put(2, "b");
    cache.put(1, "updated");
    assert(cache.get(1).value() == "updated");
    assert(cache.size() == 2);
    // 2 should now be LRU
    cache.put(3, "c");
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == "updated");
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.erase(2) == true);
    assert(!cache.get(2).has_value());
    assert(cache.erase(99) == false);
    assert(cache.size() == 2);
    // After erase, new insert should not evict anything prematurely
    cache.put(4, 40);
    assert(cache.size() == 3);
    assert(cache.get(1).has_value());
    assert(cache.get(3).has_value());
}

void test_concurrent_access() {
    LRUCache<int, int> cache(50);
    constexpr int num_threads = 4;
    constexpr int ops_per_thread = 500;

    std::vector<std::thread> threads;
    threads.reserve(num_threads);

    for (int t = 0; t < num_threads; ++t) {
        threads.emplace_back([&cache, t]() {
            for (int i = 0; i < ops_per_thread; ++i) {
                int key = (t * ops_per_thread + i) % 100;
                cache.put(key, key * 10);
                cache.get(key);
                if (i % 7 == 0) cache.erase(key);
            }
        });
    }

    for (auto& th : threads) th.join();

    // After all threads finish, cache should be in a valid state
    assert(cache.size() <= 50);
}

void test_capacity_one() {
    LRUCache<int, int> cache(1);
    cache.put(1, 1);
    assert(cache.get(1).value() == 1);
    cache.put(2, 2);
    assert(!cache.get(1).has_value());
    assert(cache.get(2).value() == 2);
    assert(cache.size() == 1);
}

int main() {
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_concurrent_access();
    test_capacity_one();
    return 0;
}
