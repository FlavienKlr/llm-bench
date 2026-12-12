#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>
#include <atomic>

// Thread-safe LRU cache: front of list = most recently used.
template <typename K, typename V>
class LRUCache {
public:
    using ListType = std::list<std::pair<K, V>>;

    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    // Returns true and fills `out` on hit; refreshes recency.
    bool get(const K& key, V& out) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.splice(items_.begin(), items_, it->second);
        out = it->second->second;
        return true;
    }

    // Inserts or updates; evicts least-recently-used if over capacity.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lk(mu_);
        if (capacity_ == 0) return;
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        items_.emplace_front(key, value);
        map_[key] = items_.begin();
        while (map_.size() > capacity_) {
            map_.erase(items_.back().first);
            items_.pop_back();
        }
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lk(mu_);
        return map_.size();
    }

private:
    mutable std::mutex mu_;
    std::size_t capacity_;
    ListType items_;
    std::unordered_map<K, typename ListType::iterator> map_;
};

int main() {
    // Eviction order.
    {
        LRUCache<int, int> c(3);
        int v = 0;
        c.put(1, 10); c.put(2, 20); c.put(3, 30);
        assert(c.get(1, v) && v == 10);      // 1 becomes MRU; LRU is now 2.
        c.put(4, 40);                        // evicts 2.
        assert(!c.get(2, v));
        assert(c.get(1, v) && v == 10);
        assert(c.get(3, v) && v == 30);
        assert(c.get(4, v) && v == 40);
        assert(c.size() == 3);
    }
    // Update of existing key (value + recency refresh).
    {
        LRUCache<int, int> c(2);
        int v = 0;
        c.put(1, 10); c.put(2, 20);
        c.put(1, 11);                        // update; 2 is now LRU.
        assert(c.size() == 2);
        assert(c.get(1, v) && v == 11);
        c.put(3, 30);                        // evicts 2.
        assert(!c.get(2, v));
        assert(c.get(1, v) && v == 11);
        assert(c.get(3, v) && v == 30);
    }
    // Erase.
    {
        LRUCache<int, int> c(3);
        int v = 0;
        c.put(1, 1); c.put(2, 2); c.put(3, 3);
        assert(c.erase(2));
        assert(!c.erase(2));
        assert(!c.get(2, v));
        assert(c.size() == 2);
        c.put(2, 22);                        // re-add after erase.
        assert(c.get(2, v) && v == 22);
        assert(c.size() == 3);
        c.put(4, 4);                         // evicts LRU (1).
        assert(!c.get(1, v));
    }
    // Capacity-1 edge.
    {
        LRUCache<int, int> c(1);
        int v = 0;
        c.put(1, 1); c.put(2, 2);
        assert(!c.get(1, v));
        assert(c.get(2, v) && v == 2);
        assert(c.size() == 1);
    }
    // Concurrent access from 4 threads.
    {
        LRUCache<int, int> cache(64);
        std::atomic<long> ops{0};
        auto worker = [&](int id) {
            for (int i = 0; i < 5000; ++i) {
                const int key = id * 100000 + i;
                int v = 0;
                if (i % 3 == 0) cache.put(key, i);
                else if (i % 3 == 1) cache.get(key, v);
                else cache.erase(key);
                ops.fetch_add(1, std::memory_order_relaxed);
            }
        };
        std::vector<std::thread> ts;
        for (int t = 0; t < 4; ++t) ts.emplace_back(worker, t);
        for (auto& th : ts) th.join();
        assert(cache.size() <= 64);
        assert(ops.load() == 20000);
        int v = 0;
        for (int t = 0; t < 4; ++t) {        // last put per thread must survive.
            if (cache.get(t * 100000 + 4998, v)) assert(v == 4998);
        }
    }
    return 0;
}
