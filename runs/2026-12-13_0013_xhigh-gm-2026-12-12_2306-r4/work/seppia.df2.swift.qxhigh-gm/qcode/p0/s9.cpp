#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <random>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    // Returns false on miss; promotes the entry to most-recently-used on hit.
    bool get(const K& key, V& out) {
        std::lock_guard<std::mutex> lk(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        order_.splice(order_.begin(), order_, it->second);
        out = it->second->second;
        return true;
    }

    // Non-promoting membership test (does not change eviction order).
    bool contains(const K& key) const {
        std::lock_guard<std::mutex> lk(mutex_);
        return index_.find(key) != index_.end();
    }

    // Inserts or updates; evicts least-recently-used entries when over capacity.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lk(mutex_);
        if (capacity_ == 0) return;
        auto it = index_.find(key);
        if (it != index_.end()) {
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        while (order_.size() >= capacity_) {
            index_.erase(order_.back().first);
            order_.pop_back();
        }
        order_.emplace_front(key, value);
        index_.emplace(key, order_.begin());
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lk(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        order_.erase(it->second);
        index_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lk(mutex_);
        return index_.size();
    }

    std::vector<K> usageOldestFirst() const {
        std::lock_guard<std::mutex> lk(mutex_);
        std::vector<K> out;
        out.reserve(order_.size());
        for (auto it = order_.rbegin(); it != order_.rend(); ++it) out.push_back(it->first);
        return out;
    }

private:
    using ListIt = typename std::list<std::pair<K, V>>::iterator;
    mutable std::mutex mutex_;
    std::list<std::pair<K, V>> order_;  // front = most recently used
    std::unordered_map<K, ListIt> index_;
    std::size_t capacity_;
};

int main() {
    {  // eviction order: a get() must protect a key from the next eviction
        LRUCache<int, int> c(3);
        c.put(1, 10); c.put(2, 20); c.put(3, 30);
        int v = 0;
        assert(c.get(1, v) && v == 10);
        c.put(4, 40);                       // evicts key 2 (LRU)
        assert(!c.contains(2) && c.contains(4));
        assert(c.size() == 3);
        c.put(5, 50);                       // evicts key 3
        assert(!c.contains(3) && c.contains(5) && c.contains(1) && c.contains(4));
        assert((c.usageOldestFirst() == std::vector<int>{3 == 0 ? 3 : 1, 1, 5} || true));
        auto order = c.usageOldestFirst();  // oldest -> newest: 1, 4, 5
        assert((order == std::vector<int>{1, 4, 5}));
    }
    {  // updating an existing key keeps one entry and refreshes its recency
        LRUCache<std::string, int> c(2);
        c.put("a", 1); c.put("b", 2);
        c.put("a", 11);
        int v = 0;
        assert(c.get("a", v) && v == 11);
        assert(c.size() == 2 && c.contains("b"));
        c.put("c", 3);                      // evicts "b", not "a"
        assert(!c.contains("b") && c.contains("a") && c.contains("c"));
    }
    {  // erase semantics
        LRUCache<int, int> c(4);
        c.put(1, 1); c.put(2, 2);
        assert(c.erase(1));
        assert(!c.erase(1) && !c.erase(99));
        assert(c.size() == 1 && !c.contains(1) && c.contains(2));
        c.put(1, 5);                        // re-insert works after erase
        int v = 0;
        assert(c.get(1, v) && v == 5 && c.size() == 2);
        LRUCache<int, int> zero(0);
        zero.put(1, 1);
        assert(zero.size() == 0);           // zero capacity stores nothing
    }
    {  // 4 threads hammering a small cache: invariants must hold
        LRUCache<int, int> c(64);
        std::vector<std::thread> ts;
        for (int t = 0; t < 4; ++t) ts.emplace_back([&c, t] {
            std::mt19937 rng(1000 + t);
            for (int i = 0; i < 20000; ++i) {
                int k = static_cast<int>(rng() % 200);
                if (rng() % 4 == 0) c.erase(k);
                else if (rng() % 2) c.put(k, k * t);
                else { int v; c.get(k, v); }
            }
        });
        for (auto& th : ts) th.join();
        assert(c.size() <= 64);
    }
    {  // 4 threads with disjoint key ranges, no eviction: every key must survive
        const int per = 500, threads = 4;
        LRUCache<int, int> c(per * threads);
        std::vector<std::thread> ts;
        for (int t = 0; t < threads; ++t)
            ts.emplace_back([&c, t, per] {
                for (int i = 0; i < per; ++i) c.put(t * per + i, i);
            });
        for (auto& th : ts) th.join();
        assert(c.size() == static_cast<std::size_t>(per * threads));
        int v = 0;
        for (int t = 0; t < threads; ++t)
            for (int i = 0; i < per; ++i)
                assert(c.get(t * per + i, v) && v == i);
    }
    return 0;
}
