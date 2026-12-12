#include <atomic>
#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Fixed-capacity LRU cache that is safe for concurrent use.
// order_ keeps the most-recently-used key at the front, LRU at the back;
// map_ points from key into that list (list iterators never invalidate).
template <typename K, typename V>
class LruCache {
public:
    explicit LruCache(std::size_t capacity) : cap_(capacity) {
        if (cap_ == 0) throw std::invalid_argument("LruCache: capacity must be > 0");
    }

    LruCache(const LruCache&) = delete;
    LruCache& operator=(const LruCache&) = delete;

    // Copies the stored value out and marks `key` as most recently used.
    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second);
        return it->second->value;
    }

    // Inserts or updates `key`; evicts the LRU entry when the cache is full.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mu_);
        if (auto it = map_.find(key); it != map_.end()) {   // update in place
            it->second->value = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (map_.size() >= cap_) {                          // capacity eviction
            map_.erase(order_.back().key);
            order_.pop_back();
        }
        order_.emplace_front(Node{key, value});
        map_.emplace(key, order_.begin());
    }

    // Removes `key`; returns false if it was not present.
    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second);
        map_.erase(it);
        return true;
    }

    // Membership test that intentionally does NOT change recency order.
    bool peek(const K& key) const {
        std::lock_guard<std::mutex> lock(mu_);
        return map_.find(key) != map_.end();
    }

    std::size_t size() const { std::lock_guard<std::mutex> lock(mu_); return map_.size(); }
    std::size_t capacity() const { return cap_; }

private:
    struct Node { K key; V value; };

    mutable std::mutex mu_;
    std::size_t cap_;
    std::list<Node> order_;
    std::unordered_map<K, typename std::list<Node>::iterator> map_;
};

static void testEvictionOrder() {
    LruCache<int, std::string> c(3);
    c.put(1, "one"); c.put(2, "two"); c.put(3, "three");
    assert(c.size() == 3 && c.capacity() == 3);
    assert(c.get(1).value() == "one");          // makes 2 the LRU entry
    c.put(4, "four");                           // evicts 2
    assert(!c.peek(2) && c.peek(1) && c.peek(3) && c.peek(4));
    assert(c.size() == 3);                      // eviction, not growth
    c.put(5, "five");                           // 3 is now LRU -> evicted
    assert(!c.peek(3) && c.peek(1) && c.peek(4) && c.peek(5));
    // An update also refreshes recency.
    LruCache<int, int> d(2);
    d.put(1, 1); d.put(2, 2); d.put(1, 10); d.put(3, 3);
    assert(!d.peek(2) && d.peek(1) && d.peek(3) && d.size() == 2);
}

static void testUpdateExistingKey() {
    LruCache<std::string, int> c(2);
    c.put("a", 1); c.put("b", 2);
    c.put("a", 11);                             // update, not a new entry
    assert(c.size() == 2);
    assert(*c.get("a") == 11 && *c.get("b") == 2);
    assert(!c.get("zz").has_value());
    c.put("c", 3);                              // "b" was LRU -> evicted
    assert(!c.peek("b") && c.peek("a") && c.peek("c"));
}

static void testErase() {
    LruCache<int, int> c(3);
    for (int i = 0; i < 3; ++i) c.put(i, i * 10);
    assert(c.erase(1) && !c.erase(1) && c.size() == 2);
    assert(!c.get(1).has_value() && c.peek(0) && c.peek(2));
    c.put(7, 70);                               // room again: no eviction
    assert(c.size() == 3 && c.peek(0) && c.peek(2) && c.peek(7));
    c.erase(0); c.erase(2); c.erase(7);
    assert(c.size() == 0 && !c.get(7).has_value());
}

static void testConcurrentAccess() {
    constexpr int kThreads = 4, kOps = 20000;
    LruCache<int, int> c(64);
    for (int i = 0; i < 64; ++i) c.put(i, i);

    std::atomic<long long> hits{0}, misses{0};
    std::vector<std::thread> pool;
    for (int t = 0; t < kThreads; ++t) {
        pool.emplace_back([&c, &hits, &misses, t] {
            std::mt19937 rng(0x9E3779B9u + static_cast<unsigned>(t));
            for (int i = 0; i < kOps; ++i) {
                const int key = static_cast<int>(rng() % 96);
                switch (rng() % 3) {
                    case 0: if (c.get(key).has_value()) ++hits; else ++misses; break;
                    case 1: c.put(key, key * 3); break;
                    default: c.erase(key); break;
                }
                if (i % 500 == 0) assert(c.size() <= c.capacity());  // invariant
            }
        });
    }
    for (auto& th : pool) th.join();

    assert(c.size() <= c.capacity());
    assert(hits + misses == static_cast<long long>(kThreads) * kOps);
    assert(hits > 0 && misses > 0);
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrentAccess();
    bool threw = false;
    try { LruCache<int, int> zero(0); } catch (const std::invalid_argument&) { threw = true; }
    assert(threw);
    assert(true);  // silences unused warning on NDEBUG builds
    return 0;
}
