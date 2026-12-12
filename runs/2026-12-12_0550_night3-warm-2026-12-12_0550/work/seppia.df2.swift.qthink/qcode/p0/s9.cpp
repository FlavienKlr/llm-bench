#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Thread-safe LRU cache: front of list = most recently used, back = eviction victim.
template <typename Key, typename Value>
class LruCache {
public:
    explicit LruCache(std::size_t capacity) : capacity_(capacity) {}

    bool get(const Key& key, Value& out) {
        std::lock_guard<std::mutex> lk(mtx_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        order_.splice(order_.begin(), order_, it->second);
        out = it->second->second;
        return true;
    }

    void put(const Key& key, const Value& value) {
        std::lock_guard<std::mutex> lk(mtx_);
        if (capacity_ == 0) return;
        auto it = index_.find(key);
        if (it != index_.end()) {                 // update existing key + refresh recency
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (order_.size() >= capacity_) {         // evict least recently used
            index_.erase(order_.back().first);
            order_.pop_back();
        }
        order_.emplace_front(key, value);
        index_[key] = order_.begin();
    }

    bool erase(const Key& key) {
        std::lock_guard<std::mutex> lk(mtx_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        order_.erase(it->second);
        index_.erase(it);
        return true;
    }

    std::size_t size() const { std::lock_guard<std::mutex> lk(mtx_); return order_.size(); }
    std::size_t capacity() const { return capacity_; }

private:
    using List = std::list<std::pair<Key, Value>>;
    using Iter = typename List::iterator;
    std::size_t capacity_;
    mutable std::mutex mtx_;
    List order_;
    std::unordered_map<Key, Iter> index_;
};

int main() {
    int v = 0;

    // --- eviction order ---
    LruCache<int, int> c(3);
    c.put(1, 100); c.put(2, 200); c.put(3, 300);
    assert(c.get(1, v) && v == 100);   // 1 becomes MRU, 2 is now LRU
    c.put(4, 400);                     // evicts 2
    assert(c.size() == 3 && c.capacity() == 3);
    assert(!c.get(2, v) && c.get(1, v) && c.get(3, v) && c.get(4, v));

    // --- update of an existing key (no growth, refreshes recency) ---
    c.put(1, 111);
    assert(c.size() == 3 && c.get(1, v) && v == 111);
    c.put(5, 500);                     // order is [1,4,3] -> evicts 3
    assert(!c.get(3, v) && c.size() == 3);
    assert(c.get(1, v) && v == 111 && c.get(4, v) && v == 400 && c.get(5, v) && v == 500);

    // --- erase ---
    assert(c.erase(4) && !c.erase(4) && !c.get(4, v) && c.size() == 2);
    c.put(4, 400);
    assert(c.get(4, v) && v == 400 && c.size() == 3);

    // --- degenerate capacities ---
    LruCache<int, int> one(1);
    one.put(1, 1); one.put(2, 2);
    assert(!one.get(1, v) && one.get(2, v) && one.size() == 1);
    LruCache<int, int> zero(0);
    zero.put(1, 1);
    assert(zero.size() == 0 && !zero.get(1, v) && !zero.erase(1));

    // --- concurrent access: 4 threads on disjoint key blocks ---
    {
        const int kThreads = 4, kIters = 2000;
        LruCache<int, int> cache(64);
        std::vector<std::thread> ts;
        for (int t = 0; t < kThreads; ++t) {
            ts.emplace_back([&cache, t, kIters] {
                for (int i = 0; i < kIters; ++i) {
                    int key = t * 100000 + i;
                    cache.put(key, key * 2);
                    int got;
                    if (cache.get(key, got)) assert(got == key * 2);
                    if (i > 0 && i % 7 == 0) cache.erase(key - 1);
                }
            });
        }
        for (auto& th : ts) th.join();
        assert(cache.size() <= cache.capacity());
        int hits = 0, got;
        for (int t = 0; t < kThreads; ++t)
            for (int i = 0; i < kIters; ++i)
                if (cache.get(t * 100000 + i, got)) { assert(got == (t * 100000 + i) * 2); ++hits; }
        assert(hits == static_cast<int>(cache.size()));
    }

    // --- concurrent access: 4 threads fighting over the same hot keys ---
    {
        LruCache<std::string, int> hot(4);
        std::vector<std::thread> ts;
        for (int t = 0; t < 4; ++t) {
            ts.emplace_back([&hot, t] {
                for (int i = 0; i < 5000; ++i) {
                    int key = i % 10;
                    hot.put("k" + std::to_string(key), key);
                    int got;
                    if (hot.get("k" + std::to_string(key), got)) assert(got == key);
                    hot.erase("k" + std::to_string((i + 1) % 10));
                }
            });
        }
        for (auto& th : ts) th.join();
        assert(hot.size() <= hot.capacity());
    }

    assert(true);  // all unit tests passed
    return 0;
}
