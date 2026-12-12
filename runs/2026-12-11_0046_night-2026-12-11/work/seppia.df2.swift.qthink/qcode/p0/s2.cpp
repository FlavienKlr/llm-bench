#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstddef>
#include <list>
#include <mutex>
#include <random>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Thread-safe LRU cache: front of order_ == most recently used.
template <typename K, typename V>
class LruCache {
public:
    explicit LruCache(std::size_t capacity) : capacity_(capacity) {}

    // Returns true if key exists; refreshes recency on hit.
    bool get(const K& key, V& out) {
        std::lock_guard<std::mutex> lk(m_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        order_.splice(order_.begin(), order_, it->second);
        out = it->second->second;
        return true;
    }

    void put(const K& key, const V& value) {
        if (capacity_ == 0) return;
        std::lock_guard<std::mutex> lk(m_);
        auto it = index_.find(key);
        if (it != index_.end()) {                 // update in place, refresh recency
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        order_.emplace_front(key, value);         // new entry becomes MRU
        index_.emplace(key, order_.begin());
        if (order_.size() > capacity_) {          // evict least recently used
            auto lru = std::prev(order_.end());
            index_.erase(lru->first);
            order_.erase(lru);
        }
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lk(m_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        order_.erase(it->second);
        index_.erase(it);
        return true;
    }

    std::size_t size() const { std::lock_guard<std::mutex> lk(m_); return order_.size(); }
    std::size_t capacity() const { return capacity_; }
    bool empty() const { return size() == 0; }

private:
    using List = std::list<std::pair<K, V>>;
    List order_;
    std::unordered_map<K, typename List::iterator> index_;
    std::size_t capacity_;
    mutable std::mutex m_;
};

int main() {
    // --- 1. eviction order ---
    {
        LruCache<int, int> c(3);
        int v = 0;
        assert(c.empty());
        assert(!c.get(7, v));
        c.put(1, 10); c.put(2, 20); c.put(3, 30);
        assert(c.size() == 3 && c.capacity() == 3);
        assert(c.get(1, v) && v == 10);   // 1 becomes MRU, so 2 is now LRU
        c.put(4, 40);                     // evicts 2
        assert(c.size() == 3);
        assert(!c.get(2, v));
        assert(c.get(1, v) && v == 10);
        assert(c.get(3, v) && v == 30);
        assert(c.get(4, v) && v == 40);
        c.put(5, 50);                     // 3 is LRU now -> evicted
        assert(!c.get(3, v) && c.get(5, v));
        // sequential fill keeps exactly the last 'capacity' keys
        LruCache<int, int> s(10);
        for (int i = 0; i < 20; ++i) s.put(i, i * i);
        assert(s.size() == 10);
        for (int i = 0; i < 10; ++i) assert(!s.get(i, v));
        for (int i = 10; i < 20; ++i) assert(s.get(i, v) && v == i * i);
    }

    // --- 2. updating an existing key ---
    {
        LruCache<int, int> u(2);
        int v = 0;
        u.put(1, 1); u.put(2, 2);
        u.put(1, 111);                    // overwrite, no growth, refreshes recency
        assert(u.size() == 2);
        u.put(3, 3);                      // 2 is LRU -> evicted, not 1
        assert(u.get(1, v) && v == 111);
        assert(!u.get(2, v));
        assert(u.get(3, v) && v == 3);
        LruCache<int, int> z(0);          // zero capacity stores nothing
        z.put(1, 1);
        assert(z.empty() && !z.get(1, v));
    }

    // --- 3. erase ---
    {
        LruCache<int, int> e(3);
        int v = 0;
        e.put(1, 1); e.put(2, 2); e.put(3, 3);
        assert(e.erase(2) && !e.erase(2));
        assert(e.size() == 2);
        assert(!e.get(2, v));
        assert(e.get(1, v) && e.get(3, v));
        e.put(4, 4); e.put(5, 5);         // evictions continue correctly after erase
        assert(e.size() == 3);
        assert(!e.get(1, v) && !e.get(2, v));
        assert(e.get(3, v) && e.get(4, v) && e.get(5, v));
        assert(e.erase(999) == false);
    }

    // --- 4. concurrent access from 4 threads ---
    {
        constexpr std::size_t kCapacity = 64, kKeys = 256, kOps = 4000;
        LruCache<std::size_t, std::size_t> shared(kCapacity);
        std::vector<std::thread> workers;
        for (std::size_t t = 0; t < 4; ++t) {
            workers.emplace_back([&shared, t] {
                std::mt19937 rng(1234u + t);
                std::uniform_int_distribution<std::size_t> key(0, kKeys - 1);
                std::size_t v = 0;
                for (std::size_t i = 0; i < kOps; ++i) {
                    std::size_t k = key(rng);
                    switch (rng() % 10) {
                        case 0: case 1: case 2: case 3: case 4: case 5:
                            shared.put(k, i); break;
                        case 6: case 7: case 8:
                            (void)shared.get(k, v); break;
                        default:
                            (void)shared.erase(k); break;
                    }
                }
                assert(shared.size() <= kCapacity);
            });
        }
        for (auto& w : workers) w.join();
        assert(shared.size() <= kCapacity);
        std::printf("all tests passed (final size %zu)\n", shared.size());
    }
    return 0;
}
