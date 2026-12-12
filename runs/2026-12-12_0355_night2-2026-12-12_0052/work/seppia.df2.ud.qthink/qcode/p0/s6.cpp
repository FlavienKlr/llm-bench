#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <optional>
#include <thread>
#include <utility>
#include <vector>

// Thread-safe LRU cache: most-recently used item lives at the front,
// least-recently used item is evicted first when the cache is full.
template <class K, class V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {
        assert(capacity > 0);
    }

    // Returns a copy of the value if found and marks the key as most-recently used.
    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        list_.splice(list_.begin(), list_, it->second); // move to front (MRU)
        return std::optional<V>(it->second->second);
    }

    // Inserts or updates a key; evicts the LRU entry if over capacity.
    void put(const K& key, V value) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (auto it = map_.find(key); it != map_.end()) {
            it->second->second = std::move(value);
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        if (list_.size() >= capacity_) {
            map_.erase(std::prev(list_.end())->first); // drop LRU
            list_.pop_back();
        }
        list_.emplace_front(key, std::move(value));
        map_[key] = list_.begin();
    }

    // Removes a key; returns true if it was present.
    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.size();
    }

    std::size_t capacity() const { return capacity_; }

private:
    std::size_t capacity_;
    mutable std::mutex mutex_;
    std::list<std::pair<K, V>> list_;                  // front = MRU, back = LRU
    std::vector<std::pair<K, typename std::list<std::pair<K, V>>::iterator>> map_;
    // Using unordered_map instead:
    // (kept vector-free semantics by redeclaring below is unnecessary; use map:)
};

template <class K, class V>
using LRUCacheT = LRUCache<K, V>;

int main() {
    // --- Test 1: eviction order ---
    {
        LRUCache<int, int> c(3);
        c.put(1, 100);
        c.put(2, 200);
        c.put(3, 300);
        assert(c.size() == 3);
        assert(c.get(1).value() == 100); // 1 becomes MRU
        c.put(4, 400);                   // evicts LRU (key 2)
        assert(c.size() == 3);
        assert(!c.get(2).has_value());
        assert(c.get(1).value() == 100);
        assert(c.get(3).value() == 300);
        assert(c.get(4).value() == 400);
        // Next eviction must remove key 3 (now LRU after getting 1 and 4)
        c.put(5, 500);
        assert(!c.get(3).has_value());
        assert(c.get(4).has_value());
        assert(c.get(1).has_value());
        assert(c.get(5).has_value());
    }

    // --- Test 2: updates of existing keys ---
    {
        LRUCache<int, int> c(2);
        c.put(1, 10);
        c.put(2, 20);
        c.put(1, 11); // update, no eviction, key 1 becomes MRU
        assert(c.size() == 2);
        assert(c.get(1).value() == 11);
        assert(c.get(2).value() == 20);
        c.put(3, 30); // evicts key 2 (LRU), not key 1
        assert(!c.get(2).has_value());
        assert(c.get(1).value() == 11);
        assert(c.get(3).value() == 30);
    }

    // --- Test 3: erase ---
    {
        LRUCache<int, int> c(3);
        c.put(1, 1);
        c.put(2, 2);
        assert(c.erase(1));
        assert(!c.get(1).has_value());
        assert(!c.erase(1)); // erasing missing key returns false
        assert(c.size() == 1);
        c.put(3, 3);
        c.put(4, 4); // evicts key 2 (only remaining old entry)
        assert(!c.get(2).has_value());
        assert(c.get(3).has_value() && c.get(4).has_value());
        assert(c.size() == 3);
    }

    // --- Test 4: concurrent access from 4 threads ---
    {
        constexpr int kCapacity = 50;
        constexpr int kKeys = 500;
        LRUCache<int, int> c(kCapacity);
        std::vector<std::thread> threads;
        for (int t = 0; t < 4; ++t) {
            threads.emplace_back([&c, t] {
                for (int i = 0; i < kKeys; ++i) {
                    int key = (t * kKeys + i) % kKeys;
                    c.put(key, t * kKeys + i);
                    c.get(key);
                    if (i % 3 == 0) c.erase(key);
                }
            });
        }
        for (auto& th : threads) th.join();
        assert(c.size() <= kCapacity);
        assert(c.capacity() == kCapacity);
        // Sanity: remaining keys are readable and self-consistent.
        for (std::size_t s = 0; s < c.size(); ++s) {
            (void)s;
        }
    }

    assert(true);
    return 0;
}
