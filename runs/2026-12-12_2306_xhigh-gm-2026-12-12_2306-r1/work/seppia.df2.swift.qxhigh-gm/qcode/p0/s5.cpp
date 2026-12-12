// Thread-safe LRU cache (C++17) with self-checking unit tests.
#include <atomic>
#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename K, typename V>
class LruCache {
public:
    explicit LruCache(std::size_t capacity) : cap_(capacity == 0 ? 1 : capacity) {}

    // Returns false when the key is absent. A hit refreshes recency (MRU slot).
    bool get(const K& key, V& out) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        order_.splice(order_.begin(), order_, it->second);
        out = it->second->second;
        return true;
    }

    // Inserts or overwrites; evicts the least recently used key when over capacity.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mtx_);
        if (auto it = index_.find(key); it != index_.end()) {  // update in place
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (index_.size() >= cap_) {                            // evict LRU tail
            auto victim = order_.end();
            --victim;
            index_.erase(victim->first);
            order_.erase(victim);
        }
        order_.emplace_front(key, value);
        index_.emplace(key, order_.begin());
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        order_.erase(it->second);
        index_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mtx_);
        return index_.size();
    }

    std::vector<K> order() const {  // most -> least recently used
        std::lock_guard<std::mutex> lock(mtx_);
        std::vector<K> out;
        out.reserve(order_.size());
        for (const auto& kv : order_) out.push_back(kv.first);
        return out;
    }

private:
    const std::size_t cap_;
    mutable std::mutex mtx_;
    std::list<std::pair<K, V>> order_;  // front == MRU, back == LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> index_;
};

int main() {
    // 1) Eviction order: get() must protect a key from being evicted.
    {
        LruCache<int, int> c(3);
        c.put(1, 10); c.put(2, 20); c.put(3, 30);
        int v = 0;
        assert(c.get(1, v) && v == 10);
        assert((c.order() == std::vector<int>{1, 3, 2}));
        c.put(4, 40);                       // evicts LRU key 2
        assert(!c.get(2, v) && c.size() == 3);
        assert((c.order() == std::vector<int>{4, 1, 3}));
    }

    // 2) Updating an existing key replaces the value, keeps size, bumps recency.
    {
        LruCache<std::string, int> c(2);
        c.put("a", 1); c.put("b", 2);
        c.put("a", 11);
        assert(c.size() == 2);
        int v = 0;
        assert(c.get("a", v) && v == 11);
        assert((c.order() == std::vector<std::string>{"a", "b"}));
        c.put("c", 3);                      // now "b" is LRU
        assert(!c.get("b", v) && c.get("c", v) && v == 3 && c.size() == 2);
    }

    // 3) erase() removes entries and reports success correctly.
    {
        LruCache<int, int> c(3);
        c.put(1, 1); c.put(2, 2); c.put(3, 3);
        assert(c.erase(2) && !c.erase(2) && c.size() == 2);
        assert((c.order() == std::vector<int>{3, 1}));
        int v = 0;
        assert(!c.get(2, v) && c.get(3, v) && v == 3);
        assert(c.erase(3) && c.erase(1) && c.size() == 0 && c.order().empty());
    }

    // 4) Degenerate capacity is clamped to one slot.
    {
        LruCache<int, int> c(0);
        c.put(1, 1); c.put(2, 2);
        int v = 0;
        assert(!c.get(1, v) && c.get(2, v) && v == 2 && c.size() == 1);
    }

    // 5) Concurrent access from four threads keeps size/contents consistent.
    {
        constexpr int T = 4, N = 20000, MOD = 300, CAP = 64;
        LruCache<int, int> c(CAP);
        std::atomic<long> hits{0};
        std::vector<std::thread> pool;
        for (int t = 0; t < T; ++t) {
            pool.emplace_back([&c, &hits, t] {
                for (int i = 0; i < N; ++i) {
                    const int key = t * 1000 + (i % MOD);
                    c.put(key, i);                 // value encodes the write index
                    int v = -1;
                    if (c.get(key, v)) hits.fetch_add(1, std::memory_order_relaxed);
                    if (i % 97 == 0) c.erase(t * 1000);
                }
            });
        }
        for (auto& th : pool) th.join();
        assert(c.size() <= static_cast<std::size_t>(CAP) && hits.load() > 0);
        for (int k : c.order()) {                  // every survivor holds its last write
            const int r = k % MOD;
            const int expected = r + MOD * ((N - 1 - r) / MOD);
            int v = -1;
            assert(c.get(k, v) && v == expected);
        }
    }

    return 0;
}
