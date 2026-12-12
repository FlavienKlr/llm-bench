#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <optional>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Thread-safe Least-Recently-Used cache.
// A std::list keeps entries in MRU -> LRU order; a hash map maps keys to
// list iterators. Every public method holds the mutex for its whole body.
template <typename K, typename V>
class LruCache {
public:
    explicit LruCache(std::size_t capacity) : capacity_(capacity) {}

    // Insert or update `key`. Returns true if an existing key was updated.
    bool put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {                                 // update path
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);     // becomes MRU
            return true;
        }
        if (map_.size() >= capacity_) {                         // capacity path
            if (list_.empty()) return false;                    // degenerate cap=0
            evictLru();
        }
        list_.emplace_front(key, value);
        map_.emplace(key, list_.begin());
        return false;
    }

    // Look up `key`, promoting it to most-recently-used. Empty if absent.
    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        list_.splice(list_.begin(), list_, it->second);         // becomes MRU
        return it->second->second;
    }

    // Remove `key`. Returns true if the key was present.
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

private:
    void evictLru() {                    // caller holds the mutex
        map_.erase(list_.back().first);
        list_.pop_back();
    }

    mutable std::mutex mutex_;
    std::size_t capacity_;
    std::list<std::pair<K, V>> list_;    // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // --- Eviction order: least-recently-used entry is evicted ---
    LruCache<int, int> cache(3);
    cache.put(1, 100);
    cache.put(2, 200);
    cache.put(3, 300);
    assert(cache.get(1).value() == 100);   // 1 becomes most recently used
    cache.put(4, 400);                     // full -> evicts LRU (key 2)
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 100);
    assert(cache.get(3).value() == 300);
    assert(cache.get(4).value() == 400);
    assert(cache.size() == 3);

    // --- Updating an existing key replaces the value, no eviction ---
    assert(cache.put(1, 111) == true);
    assert(cache.get(1).value() == 111);
    assert(cache.size() == 3);

    // --- Erase ---
    assert(cache.erase(3) == true);
    assert(!cache.get(3).has_value());
    assert(cache.erase(3) == false);       // second erase misses
    assert(cache.size() == 2);

    // Eviction chain after erase: MRU->LRU order is now 1, 4.
    cache.put(5, 500);                     // full -> evicts 4
    assert(!cache.get(4).has_value());
    assert(cache.get(1).value() == 111);
    assert(cache.get(5).value() == 500);

    // --- Concurrent access from 4 threads ---
    LruCache<int, int> shared(64);
    std::vector<std::thread> threads;
    threads.reserve(4);
    for (int t = 0; t < 4; ++t) {
        threads.emplace_back([&shared, t] {
            for (int i = 0; i < 1000; ++i) {
                const int key = (t * 17 + i) % 120;  // overlaps across threads
                shared.put(key, i);
                (void)shared.get(key);
                if (i % 7 == 0) shared.erase(key);
            }
        });
    }
    for (std::thread& th : threads) th.join();
    assert(shared.size() <= 64);
    assert(shared.size() > 0);            // last-finishing thread left a key

    // Cache remains consistent after concurrent load.
    shared.put(7, 777);
    assert(shared.get(7).value() == 777);
    assert(shared.size() <= 64);

    // All tests passed.
}
