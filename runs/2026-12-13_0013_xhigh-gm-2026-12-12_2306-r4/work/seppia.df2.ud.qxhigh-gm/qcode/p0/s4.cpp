// Thread-safe LRU cache (C++17): get / put / erase with capacity eviction.
// Unit tests use plain <cassert>, including a 4-thread concurrent stress test.
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdio>
#include <list>
#include <memory>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

template <typename K, typename V>
class LruCache {
public:
    using Ptr = std::shared_ptr<V>;

    explicit LruCache(std::size_t capacity) : cap_(capacity) {}

    LruCache(const LruCache&) = delete;
    LruCache& operator=(const LruCache&) = delete;

    // Copy of the stored value, or nullptr on miss; promotes entry to MRU.
    Ptr get(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return nullptr;
        order_.splice(order_.begin(), order_, it->second);   // promote to front
        return std::make_shared<V>(it->second->val);
    }

    // Insert or update; returns true if an entry had to be evicted.
    bool put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mu_);
        if (cap_ == 0) return false;
        if (auto it = map_.find(key); it != map_.end()) {   // existing key: update
            it->second->val = value;
            order_.splice(order_.begin(), order_, it->second);
            return false;
        }
        bool evicted = false;
        while (map_.size() >= cap_) {                       // drop LRU (back)
            map_.erase(order_.back().key);
            order_.pop_back();
            ++evictions_;
            evicted = true;
        }
        order_.emplace_front(Node{key, value});
        map_.emplace(key, order_.begin());
        return evicted;
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const { std::lock_guard<std::mutex> l(mu_); return map_.size(); }
    std::size_t evictions() const { std::lock_guard<std::mutex> l(mu_); return evictions_; }
    std::size_t capacity() const { return cap_; }

    bool contains(const K& key) const {
        std::lock_guard<std::mutex> l(mu_);
        return map_.find(key) != map_.end();
    }

    // Snapshot of keys, least-recently-used first (for observing eviction order).
    std::vector<K> lruOrder() const {
        std::lock_guard<std::mutex> l(mu_);
        std::vector<K> out;
        out.reserve(order_.size());
        for (const Node& n : order_) out.push_back(n.key);
        std::reverse(out.begin(), out.end());
        return out;
    }

private:
    struct Node { K key; V val; };
    mutable std::mutex mu_;
    std::list<Node> order_;   // front = most recently used, back = least recently used
    std::unordered_map<K, typename std::list<Node>::iterator> map_;
    std::size_t cap_;
    std::size_t evictions_ = 0;
};

static void testEvictionOrder() {
    LruCache<int, int> c(3);
    assert(c.capacity() == 3 && c.size() == 0);
    assert(c.get(1) == nullptr);                       // miss on empty cache
    assert(!c.put(1, 10) && !c.put(2, 20) && !c.put(3, 30));
    assert(c.size() == 3 && c.evictions() == 0);
    assert(*c.get(1) == 10);                           // get promotes 1 -> LRU order 2,3,1
    const std::vector<int> want{2, 3, 1};
    assert(c.lruOrder() == want);
    assert(c.put(4, 40));                              // at capacity: evicts LRU key 2
    assert(!c.contains(2) && c.evictions() == 1);
    const std::vector<int> after{3, 1, 4};
    assert(c.lruOrder() == after && c.size() == 3);
}

static void testUpdateExistingKey() {
    LruCache<int, int> c(2);
    c.put(1, 1);
    c.put(2, 2);
    assert(!c.put(1, 111));                            // update: no eviction
    assert(c.size() == 2 && c.evictions() == 0);
    assert(*c.get(1) == 111 && *c.get(2) == 2);
    const std::vector<int> order{2, 1};                // 1 became most recently used
    assert(c.lruOrder() == order);
    assert(c.put(3, 3));                               // now key 2 (LRU) is evicted
    assert(!c.contains(2) && c.contains(1) && c.contains(3));
}

static void testErase() {
    LruCache<std::string, int> c(3);
    c.put("a", 1); c.put("b", 2); c.put("c", 3);
    assert(c.erase("b") && !c.erase("b"));
    assert(c.size() == 2 && !c.contains("b") && c.get("b") == nullptr);
    const std::vector<std::string> want{"a", "c"};
    assert(c.lruOrder() == want);
    assert(!c.put("d", 4));                            // erase freed a slot: no eviction
    assert(c.evictions() == 0 && c.size() == 3);
    assert(c.put("e", 5));
    assert(!c.contains("a") && c.contains("c") && c.contains("d") && c.contains("e"));
}

static void testConcurrentAccess() {
    constexpr int kThreads = 4, kOps = 5000;
    constexpr std::size_t kCap = 200;
    LruCache<int, int> cache(kCap);                    // key space overlaps across threads
    std::vector<std::thread> pool;
    pool.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t) {
        pool.emplace_back([&cache, t] {
            std::mt19937 rng(0x5EEDu + static_cast<unsigned>(t));
            for (int i = 0; i < kOps; ++i) {
                const int key = static_cast<int>(rng() % 60);
                switch (rng() % 4) {                   // value encodes key and writer id
                    case 0: case 1: cache.put(key, key * 1000 + t); break;
                    case 2: (void)cache.get(key); break;
                    default:      (void)cache.erase(key); break;
                }
            }
        });
    }
    for (auto& w : pool) w.join();

    assert(cache.size() > 0 && cache.size() <= kCap);
    assert(cache.evictions() > 0);
    const std::vector<int> order = cache.lruOrder();
    assert(order.size() == cache.size());
    assert(std::unordered_set<int>(order.begin(), order.end()).size() == order.size());
    for (int key : order) {                            // every reported key is really present
        auto val = cache.get(key);
        assert(val != nullptr);
        assert(*val / 1000 == key && *val % 1000 < kThreads);
    }
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrentAccess();
    std::puts("All LRU cache tests passed.");
    return 0;
}
