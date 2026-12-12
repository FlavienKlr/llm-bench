#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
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
        order_.splice(order_.begin(), order_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (order_.size() == capacity_) {
            auto& last = order_.back();
            map_.erase(last.first);
            order_.pop_back();
        }
        order_.emplace_front(key, value);
        map_[key] = order_.begin();
    }

    bool erase(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock lock(mu_);
        return map_.size();
    }

private:
    std::size_t capacity_;
    mutable std::shared_mutex mu_;
    std::list<std::pair<K, V>> order_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // --- Test eviction order ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(3, 300);
        // Eviction: adding 4 should evict key 1 (least recently used)
        cache.put(4, 400);
        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == 200);
        assert(cache.get(3).value() == 300);
        assert(cache.get(4).value() == 400);
        assert(cache.size() == 3);
    }

    // --- Test update of existing key ---
    {
        LRUCache<int, std::string> cache(2);
        cache.put(1, "a");
        cache.put(2, "b");
        cache.put(1, "updated"); // update existing key
        assert(cache.get(1).value() == "updated");
        assert(cache.size() == 2);
        // Key 1 was updated so key 2 is now least recently used
        cache.put(3, "c"); // evicts key 2
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == "updated");
        assert(cache.get(3).value() == "c");
    }

    // --- Test erase ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2));
        assert(!cache.get(2).has_value());
        assert(!cache.erase(99)); // erase non-existent
        assert(cache.size() == 2);
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
    }

    // --- Test LRU ordering with get promoting ---
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.get(1); // promote 1
        cache.put(3, 30); // evicts 2 (now least recently used)
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
    }

    // --- Concurrent access from 4 threads ---
    {
        LRUCache<int, int> cache(50);
        std::jthread threads[4]; // C++20 jthread, but we'll use std::thread
        std::thread t[4];
        std::atomic<bool> start{false};

        for (int i = 0; i < 4; ++i) {
            t[i] = std::thread([&cache, i, &start]() {
                while (!start.load(std::memory_order_acquire))
                    std::this_thread::yield();
                for (int j = 0; j < 1000; ++j) {
                    int key = (i * 1000 + j) % 200;
                    cache.put(key, j);
                    cache.get(key);
                    if (j % 5 == 0) cache.erase(key);
                }
            });
        }
        start.store(true, std::memory_order_release);
        for (auto& th : t) th.join();
        // If we reach here without crash/deadlock, concurrency test passes
        assert(cache.size() <= 50);
    }

    // --- Test capacity eviction at boundary ---
    {
        LRUCache<std::string, int> cache(1);
        cache.put("x", 1);
        assert(cache.get("x").value() == 1);
        cache.put("y", 2); // evicts "x"
        assert(!cache.get("x").has_value());
        assert(cache.get("y").value() == 2);
        assert(cache.size() == 1);
    }

    // --- Test put on single-element cache repeatedly ---
    {
        LRUCache<int, int> cache(1);
        for (int i = 0; i < 100; ++i) cache.put(i, i);
        assert(cache.size() == 1);
        assert(cache.get(99).value() == 99);
    }

    return 0;
}
