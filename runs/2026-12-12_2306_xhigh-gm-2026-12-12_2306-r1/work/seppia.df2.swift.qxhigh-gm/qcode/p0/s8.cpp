// Thread-safe LRU cache (C++17) with unit tests using plain asserts.
#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename K, typename V>
class LruCache {
public:
    explicit LruCache(std::size_t capacity) : capacity_(capacity) {}

    // Returns true if found; on success stores the value and marks key as most recently used.
    bool get(const K& key, V& out) {
        std::lock_guard<std::mutex> lock(m_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        lru_.splice(lru_.begin(), lru_, it->second);  // iterators stay valid
        out = it->second->second;
        return true;
    }

    // Inserts or updates a key; evicts the least recently used entry when over capacity.
    void put(const K& key, const V& value) {
        if (capacity_ == 0) return;
        std::lock_guard<std::mutex> lock(m_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            lru_.splice(lru_.begin(), lru_, it->second);
            return;
        }
        lru_.emplace_front(key, value);
        map_.emplace(key, lru_.begin());
        if (map_.size() > capacity_) {
            map_.erase(lru_.back().first);
            lru_.pop_back();
        }
    }

    // Returns 1 if an entry was removed, 0 if the key was absent.
    std::size_t erase(const K& key) {
        std::lock_guard<std::mutex> lock(m_);
        auto it = map_.find(key);
        if (it == map_.end()) return 0;
        lru_.erase(it->second);
        map_.erase(it);
        return 1;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(m_);
        return map_.size();
    }

    // Keys ordered least-recently-used first (handy for verifying eviction order).
    std::vector<K> order() const {
        std::lock_guard<std::mutex> lock(m_);
        std::vector<K> out;
        out.reserve(lru_.size());
        for (const auto& kv : lru_) out.push_back(kv.first);
        return out;
    }

private:
    mutable std::mutex m_;
    std::size_t capacity_;
    std::list<std::pair<K, V>> lru_;  // front == most recently used
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // --- eviction order ---
    {
        LruCache<int, int> c(3);
        c.put(1, 10); c.put(2, 20); c.put(3, 30);
        int v = 0;
        assert(c.get(1, v) && v == 10);            // 1 becomes MRU: LRU..MRU = 2,3,1
        assert((c.order() == std::vector<int>{2, 3, 1}));
        c.put(4, 40);                              // over capacity -> evict key 2
        assert(c.size() == 3);
        assert(!c.get(2, v));
        assert(c.get(1, v) && v == 10);
        assert(c.get(3, v) && v == 30);
        assert(c.get(4, v) && v == 40);
        assert((c.order() == std::vector<int>{3, 4, 1}));
    }

    // --- update of an existing key keeps size and refreshes recency ---
    {
        LruCache<int, int> c(2);
        c.put(1, 100); c.put(2, 200);
        c.put(1, 111);                             // update, not an insert
        int v = 0;
        assert(c.size() == 2);
        assert(c.get(1, v) && v == 111);
        assert((c.order() == std::vector<int>{2, 1}));
        c.put(3, 300);                             // now 2 is LRU and gets evicted
        assert(c.size() == 2 && !c.get(2, v));
    }

    // --- erase ---
    {
        LruCache<int, int> c(4);
        c.put(7, 70);
        assert(c.erase(404) == 0);
        assert(c.erase(7) == 1);
        int v = 0;
        assert(c.size() == 0);
        assert(!c.get(7, v));
        c.put(5, 50);
        assert(c.get(5, v) && v == 50);
    }

    // --- zero capacity stores nothing ---
    {
        LruCache<int, int> c(0);
        c.put(1, 1);
        int v = 0;
        assert(c.size() == 0 && !c.get(1, v));
    }

    // --- concurrent access from 4 threads ---
    {
        constexpr std::size_t cap = 64, iters = 2000;
        LruCache<int, int> c(cap);
        std::vector<std::thread> ts;
        ts.reserve(4);
        for (int t = 0; t < 4; ++t) {
            ts.emplace_back([&c, t] {
                int v = 0;
                for (std::size_t i = 0; i < iters; ++i) {
                    int key = static_cast<int>((t * iters + i) % (cap * 3));
                    c.put(key, static_cast<int>(i));
                    c.get(key, v);
                    if (i % 7 == 0) c.erase(key + 1);
                    assert(c.size() <= cap);
                }
            });
        }
        for (auto& th : ts) th.join();
        assert(c.size() <= cap);
        assert(c.size() == c.order().size());
    }
    return 0;
}
