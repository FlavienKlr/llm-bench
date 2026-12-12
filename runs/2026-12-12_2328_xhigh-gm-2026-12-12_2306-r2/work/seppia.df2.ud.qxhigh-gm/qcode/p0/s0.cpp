#include <cassert>
#include <cstddef>
#include <iostream>
#include <list>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {
        assert(capacity_ > 0);
    }

    // Returns true and writes the value if found; marks key as most recently used.
    bool get(const K& key, V& out) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.splice(list_.begin(), list_, it->second);
        out = it->second->second;
        return true;
    }

    // Inserts or updates; evicts least-recently-used key when at capacity.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (auto it = map_.find(key); it != map_.end()) {
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        if (map_.size() >= capacity_) {
            map_.erase(list_.back().first);
            list_.pop_back();
        }
        list_.emplace_front(key, value);
        map_[key] = list_.begin();
    }

    // Removes a key; returns true if it existed.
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

    // Keys ordered most-recently-used to least-recently-used (test helper).
    std::vector<K> keysMRUtoLRU() const {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<K> out;
        out.reserve(list_.size());
        for (const auto& kv : list_) out.push_back(kv.first);
        return out;
    }

private:
    using Node = std::pair<K, V>;
    using ListIt = typename std::list<Node>::iterator;

    std::size_t capacity_;
    mutable std::mutex mutex_;
    std::list<Node> list_;  // front = most recently used
    std::unordered_map<K, ListIt> map_;
};

int main() {
    // Basic get/put and updates of existing keys.
    {
        LRUCache<std::string, int> c(2);
        int v = 0;
        assert(!c.get("a", v));
        c.put("a", 1);
        assert(c.get("a", v) && v == 1);
        c.put("a", 42);  // update in place, no size growth
        assert(c.get("a", v) && v == 42);
        assert(c.size() == 1);
    }

    // Eviction order: get() refreshes recency; LRU key is evicted.
    {
        LRUCache<int, int> c(3);
        int v = 0;
        c.put(1, 1); c.put(2, 2); c.put(3, 3);  // MRU->LRU: 1,2,3
        assert(c.get(1, v));                    // refresh 1
        c.put(4, 4);                            // evicts 2
        assert(!c.get(2, v));
        assert(c.get(1, v) && c.get(3, v) && c.get(4, v));
        assert((c.keysMRUtoLRU() == std::vector<int>{4, 1, 3}));
        c.put(5, 5);                            // evicts 3
        assert(!c.get(3, v) && c.get(5, v));
        assert(c.size() == 3);
    }

    // erase() semantics and freeing of eviction pressure.
    {
        LRUCache<int, int> c(2);
        int v = 0;
        c.put(1, 1); c.put(2, 2);
        assert(c.erase(1) && !c.erase(1));
        assert(!c.get(1, v) && c.size() == 1);
        c.put(3, 3);  // should NOT evict 2 since 1 was erased
        assert(c.get(2, v) && c.get(3, v) && c.size() == 2);
        assert((c.keysMRUtoLRU() == std::vector<int>{3, 2}));
    }

    // Concurrent access from 4 threads (no data races; capacity respected).
    {
        constexpr int kCapacity = 100, kIters = 20000;
        LRUCache<int, int> c(kCapacity);
        std::vector<std::thread> threads;
        threads.reserve(4);
        for (int t = 0; t < 4; ++t) {
            threads.emplace_back([&c, t] {
                int v = 0;
                for (int i = 0; i < kIters; ++i) {
                    int key = (i * 7 + t) % 1000;
                    if (i % 3 == 0) c.put(key, i);
                    else if (i % 3 == 1) c.get(key, v);
                    else c.erase(key);
                }
            });
        }
        for (auto& th : threads) th.join();
        assert(c.size() <= static_cast<std::size_t>(kCapacity));
        assert(c.size() > 0);  // cache still holds a consistent state
    }

    std::cout << "All tests passed.\n";
    return 0;
}
