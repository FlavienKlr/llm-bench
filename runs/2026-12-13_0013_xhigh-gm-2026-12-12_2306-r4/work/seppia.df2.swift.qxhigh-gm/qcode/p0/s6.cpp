// Thread-safe LRU cache: get / put / erase with capacity-based eviction (C++17).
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
    using Entry = std::pair<K, V>;

    explicit LruCache(std::size_t capacity) : capacity_(capacity) {}

    // True and writes *out when key is present; marks the entry most recently used.
    bool get(const K& key, V& out) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        order_.splice(order_.begin(), order_, it->second);
        out = it->second->second;
        return true;
    }

    // Inserts or overwrites key; evicts the least recently used entry if over capacity.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (auto it = index_.find(key); it != index_.end()) {
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (capacity_ == 0) return;
        while (order_.size() + 1 > capacity_) {
            index_.erase(order_.back().first);
            order_.pop_back();
        }
        order_.emplace_front(key, value);
        index_.emplace(key, order_.begin());
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        order_.erase(it->second);
        index_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return order_.size();
    }

private:
    const std::size_t capacity_;
    mutable std::mutex mutex_;
    std::list<Entry> order_;  // front = MRU, back = eviction victim
    std::unordered_map<K, typename std::list<Entry>::iterator> index_;
};

static void test_eviction_order() {
    LruCache<int, int> c(2);
    int v = 0;
    c.put(1, 10);
    c.put(2, 20);
    assert(c.size() == 2);
    assert(c.get(1, v) && v == 10);   // 1 becomes MRU -> order: 1, 2
    c.put(3, 30);                     // evicts 2 (LRU)
    assert(c.size() == 2);
    assert(!c.get(2, v));
    assert(c.get(1, v) && v == 10);
    assert(c.get(3, v) && v == 30);
    c.put(4, 40);                     // evicts 3
    assert(!c.get(3, v));
    assert(c.get(1, v) && c.get(4, v));
    LruCache<int, int> zero(0);       // degenerate: stores nothing
    zero.put(7, 7);
    assert(zero.size() == 0 && !zero.get(7, v));
}

static void test_update_existing_key() {
    LruCache<int, std::string> s(2);
    std::string v;
    s.put(1, "a");
    s.put(2, "b");
    s.put(1, "z");                    // overwrite + refresh recency
    assert(s.size() == 2);
    assert(s.get(1, v) && v == "z");
    s.put(3, "c");                    // 2 is now the LRU victim
    assert(!s.get(2, v));
    assert(s.get(1, v) && v == "z");
    assert(s.get(3, v) && v == "c");
}

static void test_erase() {
    LruCache<int, int> e(3);
    int v = 0;
    for (int i = 1; i <= 3; ++i) e.put(i, i * 100);
    assert(e.erase(2) && !e.erase(2));
    assert(e.size() == 2 && !e.get(2, v));
    assert(e.get(1, v) && v == 100 && e.get(3, v) && v == 300);
    e.put(4, 400);                    // freed slot: no eviction needed
    assert(e.size() == 3 && e.get(3, v) && v == 300 && e.get(4, v));
}

static void test_concurrent_access() {
    constexpr std::size_t kCapacity = 50;
    constexpr int kThreads = 4, kOps = 2000;
    LruCache<int, int> cache(kCapacity);
    std::vector<long> hits(kThreads, 0), misses(kThreads, 0), erased(kThreads, 0);
    std::vector<std::thread> workers;
    workers.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t) {
        workers.emplace_back([&, t] {
            int v = 0;
            for (int i = 0; i < kOps; ++i) {
                const int key = (t * kOps + i) % 300;   // value stored is always == key
                cache.put(key, key);
                if (cache.get(key, v)) { assert(v == key); ++hits[t]; } else { ++misses[t]; }
                if ((i & 63) == 0 && cache.erase(key)) ++erased[t];
            }
        });
    }
    for (auto& w : workers) w.join();
    long h = 0, m = 0, er = 0;
    for (int t = 0; t < kThreads; ++t) {
        assert(hits[t] + misses[t] == kOps);
        h += hits[t]; m += misses[t]; er += erased[t];
    }
    assert(h > 0 && m > 0 && er > 0);
    assert(cache.size() <= kCapacity);
    int v = 0;
    cache.put(4242, 4242);
    assert(cache.size() <= kCapacity && cache.get(4242, v) && v == 4242);
    cache.erase(4242);
    assert(!cache.get(4242, v) && cache.size() < kCapacity);
}

int main() {
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_concurrent_access();
    return 0;
}
