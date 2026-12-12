// Thread-safe LRU cache (C++17). Build & run:
//   g++ -std=c++17 -O2 -pthread lru.cpp -o lru && ./lru
// Build WITHOUT -DNDEBUG so the assert()-based tests actually run.
#include <cassert>
#include <atomic>
#include <cstddef>
#include <cstdio>
#include <list>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// LruCache<K,V>: std::list (newest at the front) + unordered_map<K, list iterator>.
// get() takes the exclusive lock even on a read, because a hit reorders the list.
template <class K, class V>
class LruCache {
public:
    explicit LruCache(std::size_t capacity) : cap_(capacity) {}

    // Returns nullopt on miss; on hit refreshes recency and copies the value out.
    std::optional<V> get(const K& k) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = idx_.find(k);
        if (it == idx_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second);   // mark most recently used
        return it->second->second;
    }

    bool get(const K& k, V& out) {  // copy-out flavour; true if the key exists
        auto hit = get(k);
        if (!hit) return false;
        out = std::move(*hit);
        return true;
    }

    bool contains(const K& k) {  // lookup that does not change the LRU order
        std::lock_guard<std::mutex> lk(mu_);
        return idx_.find(k) != idx_.end();
    }

    // Inserts or updates; if the cache is full the least recently used entry is evicted.
    void put(const K& k, const V& v) {
        std::lock_guard<std::mutex> lk(mu_);
        if (auto it = idx_.find(k); it != idx_.end()) {  // update: never evicts
            it->second->second = v;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (cap_ == 0) return;  // zero capacity keeps nothing
        if (idx_.size() >= cap_) evictLru();
        order_.emplace_front(k, v);
        idx_.emplace(k, order_.begin());
    }

    bool erase(const K& k) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = idx_.find(k);
        if (it == idx_.end()) return false;
        order_.erase(it->second);
        idx_.erase(it);
        return true;
    }

    std::size_t size() const { std::lock_guard<std::mutex> lk(mu_); return idx_.size(); }
    bool empty() const { return size() == 0; }
    std::size_t capacity() const { return cap_; }
    std::vector<K> lruOrder() const {  // newest first; used by the tests
        std::lock_guard<std::mutex> lk(mu_);
        std::vector<K> out;
        out.reserve(order_.size());
        for (const auto& kv : order_) out.push_back(kv.first);
        return out;
    }

private:
    void evictLru() {
        assert(!order_.empty() && order_.size() == idx_.size());
        idx_.erase(order_.back().first);
        order_.pop_back();
    }

    using Node = std::pair<K, V>;
    std::list<Node> order_;   // front == most recently used, back == eviction victim
    std::unordered_map<K, typename std::list<Node>::iterator> idx_;
    std::size_t cap_;
    mutable std::mutex mu_;
};

static void testBasicPutGet() {
    LruCache<int, std::string> c(2);
    std::string v;
    assert(c.size() == 0 && c.empty());
    assert(!c.get(7, v) && !c.contains(7));
    c.put(1, "one"); c.put(2, "two");
    assert(c.get(1, v) && v == "one");
    assert(c.get(2) == std::string("two"));
    c.put(3, "three");  // cache is full: the LRU entry (key 2) is evicted
    assert(c.size() == 2 && !c.contains(2) && c.contains(1) && c.contains(3));
}

static void testEvictionOrder() {
    LruCache<int, int> c(3);
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    assert((c.lruOrder() == std::vector<int>{3, 2, 1}));
    assert(c.get(1) == 1);  // touching key 1 makes key 2 the new victim
    assert((c.lruOrder() == std::vector<int>{1, 3, 2}));
    c.put(4, 4);            // evicts 2
    assert((c.lruOrder() == std::vector<int>{4, 1, 3}));
    c.put(5, 5);            // evicts 3
    assert(!c.contains(3) && c.contains(1) && c.contains(4) && c.size() == 3);
}

static void testUpdateExistingKey() {
    LruCache<int, int> c(2);
    c.put(1, 10); c.put(2, 20);
    c.put(1, 11);  // update in place: size unchanged, recency refreshed
    assert(c.size() == 2 && c.get(1) == 11);
    assert((c.lruOrder() == std::vector<int>{1, 2}));
    c.put(3, 30);  // key 2 was the LRU one, key 1 survives
    assert(c.contains(1) && c.contains(3) && !c.contains(2));
}

static void testErase() {
    LruCache<int, int> c(3);
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    assert(!c.erase(99));  // missing key
    assert(c.erase(2) && !c.contains(2) && c.size() == 2);
    assert((c.lruOrder() == std::vector<int>{3, 1}));
    c.put(4, 4); c.put(5, 5);  // the extra entry evicts key 1
    assert(c.size() == 3 && !c.contains(1));
    assert((c.lruOrder() == std::vector<int>{5, 4, 3}));
    c.put(1, 111);  // re-inserting a previously erased key works
    assert(c.get(1) == 111 && c.size() == 3);
    c.erase(5);
    assert(c.size() == 2 && c.lruOrder().size() == c.size());
}

static void testEdgeCases() {
    LruCache<int, int> zero(0);
    zero.put(1, 1);
    assert(zero.size() == 0 && !zero.contains(1) && !zero.get(1));
    LruCache<int, int> one(1);
    one.put(1, 1); one.put(2, 2);
    assert(one.size() == 1 && !one.contains(1) && one.get(2) == 2);
    one.put(2, 22);
    assert(one.size() == 1 && one.get(2) == 22);
    one.erase(2);
    assert(one.empty() && one.lruOrder().empty());
}

// 4 threads over disjoint key ranges in a roomy cache: results must be exact.
static void testConcurrentExact() {
    constexpr int T = 4, N = 500;
    LruCache<int, int> c(static_cast<std::size_t>(T) * N);
    std::vector<std::thread> pool;
    for (int t = 0; t < T; ++t)
        pool.emplace_back([&c, t, N] {
            for (int i = 0; i < N; ++i) c.put(t * N + i, t * N + i);
            for (int i = 0; i < N; ++i) assert(c.get(t * N + i) == t * N + i);
            for (int i = 0; i < N; i += 2) assert(c.erase(t * N + i));
        });
    for (auto& th : pool) th.join();
    assert(c.size() == static_cast<std::size_t>(T) * (N / 2));
    for (int t = 0; t < T; ++t)
        for (int i = 1; i < N; i += 2) assert(c.get(t * N + i) == t * N + i);
}

// 4 threads hammering a tiny, heavily contested cache: invariants only.
static void testConcurrentContended() {
    constexpr int T = 4, ITERS = 5000;
    LruCache<int, int> c(8);
    std::atomic<int> hits{0};
    std::vector<std::thread> pool;
    for (int t = 0; t < T; ++t)
        pool.emplace_back([&c, &hits, t] {
            for (int i = 0; i < ITERS; ++i) {
                const int k = (t * 37 + i * 13) % 64;  // keys overlap across threads
                c.put(k, i);
                if (c.get(k)) hits.fetch_add(1, std::memory_order_relaxed);
                if (i % 3 == 0) c.erase(k);
            }
        });
    for (auto& th : pool) th.join();
    assert(hits.load() > 0);  // the concurrent reads really did find entries
    assert(c.size() <= c.capacity() && c.lruOrder().size() == c.size());
}

int main() {
    testBasicPutGet(); testEvictionOrder(); testUpdateExistingKey();
    testErase(); testEdgeCases();
    testConcurrentExact(); testConcurrentContended();
    std::puts("all LRU cache tests passed");
    return 0;
}
