#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <optional>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Thread-safe LRU cache. The front of list_ is the most-recently-used entry.
// Capacity must be > 0. get()/put() refresh recency; put() evicts LRU when full.
template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {
        assert(capacity > 0);
    }

    LRUCache(const LRUCache&) = delete;
    LRUCache& operator=(const LRUCache&) = delete;

    // Returns the value for key (or nullopt) and marks it most-recently-used.
    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = index_.find(key);
        if (it == index_.end()) return std::nullopt;
        list_.splice(list_.begin(), list_, it->second);
        return it->second->second;
    }

    // Inserts or updates key; evicts the least-recently-used entry if over capacity.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mtx_);
        if (auto it = index_.find(key); it != index_.end()) {
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        if (list_.size() == capacity_) {
            index_.erase(list_.back().first);
            list_.pop_back();
        }
        list_.emplace_front(key, value);
        index_.emplace(key, list_.begin());
    }

    // Erases key if present; returns true if an entry was removed.
    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        list_.erase(it->second);
        index_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mtx_);
        return list_.size();
    }

    // Keys ordered most- to least-recently-used (test/inspection helper).
    std::vector<K> keysMRUtoLRU() const {
        std::lock_guard<std::mutex> lock(mtx_);
        std::vector<K> keys;
        keys.reserve(list_.size());
        for (const auto& kv : list_) keys.push_back(kv.first);
        return keys;
    }

private:
    using Node = std::pair<K, V>;
    using ListIt = typename std::list<Node>::iterator;

    std::size_t capacity_;
    mutable std::mutex mtx_;                 // guards list_ and index_
    std::list<Node> list_;                   // front = most recently used
    std::unordered_map<K, ListIt> index_;    // key -> position in list_
};

int main() {
    // Put/get, eviction order, update of an existing key, and erase.
    {
        LRUCache<int, int> c(3);
        c.put(1, 100);
        c.put(2, 200);
        c.put(3, 300);                      // recency order: [3,2,1]
        assert(c.size() == 3);
        assert(c.get(2).value() == 200);    // 2 becomes MRU: [2,3,1]
        c.put(4, 400);                      // evicts LRU key 1 -> [4,2,3]
        assert(!c.get(1).has_value());
        assert(c.keysMRUtoLRU() == std::vector<int>{4, 2, 3});
        c.put(4, 444);                      // update existing key in place
        assert(c.size() == 3);
        assert(c.get(4).value() == 444);
        assert(c.keysMRUtoLRU() == std::vector<int>{4, 2, 3});
        assert(c.erase(2) == true);
        assert(c.erase(2) == false);
        assert(!c.get(2).has_value());
        assert(c.size() == 2);
    }

    // Capacity is strictly enforced across many inserts.
    {
        LRUCache<int, int> c(2);
        for (int i = 0; i < 10; ++i) c.put(i, i * 10);
        assert(c.size() == 2);
        assert(c.keysMRUtoLRU() == std::vector<int>{9, 8});
        assert(!c.get(0).has_value());
        assert(c.get(9).value() == 90);
    }

    // Concurrent access from 4 threads hammering put/get/erase.
    {
        constexpr std::size_t kCapacity = 50;
        constexpr int kThreads = 4, kKeys = 500, kIters = 2000;
        LRUCache<int, int> cache(kCapacity);
        std::vector<std::thread> threads;
        for (int t = 0; t < kThreads; ++t) {
            threads.emplace_back([&cache, t] {
                for (int i = 0; i < kIters; ++i) {
                    const int key = t * kKeys + i % kKeys;  // disjoint ranges
                    cache.put(key, key * 2);
                    const auto v = cache.get(key);
                    assert(!v.has_value() || v.value() == key * 2);
                    if (t >= 2 && i % 5 == 0) cache.erase(key);
                }
            });
        }
        for (auto& th : threads) th.join();

        assert(cache.size() <= kCapacity);
        assert(cache.size() > 0);
        for (int t = 0; t < kThreads; ++t) {  // surviving keys stay consistent
            for (int i = 0; i < kKeys; ++i) {
                const int key = t * kKeys + i;
                const auto v = cache.get(key);
                assert(!v.has_value() || v.value() == key * 2);
            }
        }
    }

    return 0;
}
