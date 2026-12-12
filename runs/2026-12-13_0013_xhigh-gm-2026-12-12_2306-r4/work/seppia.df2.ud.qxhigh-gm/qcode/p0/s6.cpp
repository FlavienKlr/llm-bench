// Thread-safe LRU cache, C++17. Build: g++ -std=c++17 -O2 -pthread lru_cache.cpp
#include <cassert>
#include <cstddef>
#include <cstdio>
#include <list>
#include <mutex>
#include <optional>
#include <random>
#include <stdexcept>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Bounded LRU cache with O(1) get/put/erase. Every public member locks an
// internal mutex, so a single instance may be shared by many threads.
template <typename Key, typename Value>
class LRUCache {
public:
    using size_type = std::size_t;

    explicit LRUCache(size_type capacity) : cap_(capacity) {
        if (capacity == 0) throw std::invalid_argument("LRUCache: capacity must be > 0");
    }
    LRUCache(const LRUCache&) = delete;
    LRUCache& operator=(const LRUCache&) = delete;

    // Copy of the value for `key`, or nullopt if absent. Marks `key` most-recently-used.
    std::optional<Value> get(const Key& key) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return std::nullopt;
        lru_.splice(lru_.end(), lru_, it->second);  // O(1) reorder to MRU
        return it->second->value;
    }

    // Membership test; deliberately does NOT change recency order.
    bool contains(const Key& key) const {
        std::lock_guard<std::mutex> lk(mu_);
        return index_.find(key) != index_.end();
    }

    // Insert or update `key`, then evict least-recently-used keys while over capacity.
    void put(const Key& key, Value value) {
        std::lock_guard<std::mutex> lk(mu_);
        if (auto it = index_.find(key); it != index_.end()) {
            it->second->value = std::move(value);  // update: size and count unchanged
            lru_.splice(lru_.end(), lru_, it->second);
            return;
        }
        lru_.push_back(Node{key, std::move(value)});
        index_[key] = std::prev(lru_.end());
        while (index_.size() > cap_) {             // evict the oldest entry
            index_.erase(lru_.front().key);
            lru_.pop_front();
        }
    }

    // Remove `key`; true if it was present.
    bool erase(const Key& key) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        lru_.erase(it->second);
        index_.erase(it);
        return true;
    }

    size_type size() const { std::lock_guard<std::mutex> lk(mu_); return index_.size(); }
    bool empty() const { return size() == 0; }
    size_type capacity() const { return cap_; }

    // Keys from least- to most-recently-used. (Introspection aid for tests.)
    std::vector<Key> order() const {
        std::lock_guard<std::mutex> lk(mu_);
        std::vector<Key> out;
        out.reserve(lru_.size());
        for (const Node& n : lru_) out.push_back(n.key);
        return out;
    }

    // True when the list and the index agree. (Introspection aid for tests.)
    bool consistent() const {
        std::lock_guard<std::mutex> lk(mu_);
        if (index_.size() != lru_.size() || index_.size() > cap_) return false;
        for (const auto& kv : index_)
            if (kv.second->key != kv.first) return false;
        return true;
    }

private:
    struct Node { Key key; Value value; };
    mutable std::mutex mu_;
    size_type cap_;
    std::list<Node> lru_;  // front = least recently used, back = most recent
    std::unordered_map<Key, typename std::list<Node>::iterator> index_;
};

static void test_validation_and_miss() {
    bool threw = false;
    try { LRUCache<int, int> zero(0); } catch (const std::invalid_argument&) { threw = true; }
    assert(threw);
    LRUCache<int, int> c(2);
    assert(!c.get(7).has_value() && !c.contains(7));
    assert(c.empty() && c.size() == 0 && c.capacity() == 2);
}

static void test_eviction_order() {
    LRUCache<int, int> c(3);
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    assert(c.size() == 3 && c.order() == std::vector<int>({1, 2, 3}));
    assert(*c.get(1) == 1);                            // 1 becomes MRU: 2,3,1
    assert(c.order() == std::vector<int>({2, 3, 1}));
    c.put(4, 4);                                       // over capacity -> evict 2
    assert(!c.contains(2) && c.size() == 3);
    assert(c.order() == std::vector<int>({3, 1, 4}));
    c.put(5, 5);                                       // evicts 1, the current LRU
    assert(!c.contains(1) && c.contains(3) && c.contains(4) && c.contains(5));
    assert(c.order() == std::vector<int>({4, 3, 5}));
    assert(c.consistent());
}

static void test_update_existing_key() {
    LRUCache<int, int> c(3);
    c.put(1, 10); c.put(2, 20); c.put(3, 30);
    c.put(1, 11);                                      // update, not an insert
    assert(c.size() == 3 && c.contains(2) && *c.get(1) == 11);
    assert(c.order() == std::vector<int>({2, 3, 1}));
    c.put(4, 40);                                      // 2 is now the victim
    assert(!c.contains(2) && c.contains(1) && c.contains(3));
    assert(c.order() == std::vector<int>({3, 1, 4}));
    assert(c.consistent());
}

static void test_erase() {
    LRUCache<int, int> c(4);
    for (int i = 0; i < 4; ++i) c.put(i, i * i);
    assert(c.order() == std::vector<int>({0, 1, 2, 3}));
    assert(c.erase(2) && !c.erase(2));
    assert(!c.contains(2) && c.size() == 3);
    assert(c.order() == std::vector<int>({0, 1, 3}));
    c.erase(0); c.erase(3);
    assert(c.size() == 1 && c.order() == std::vector<int>({1}));
    c.put(0, 100);                                     // key reusable after erase
    assert(*c.get(0) == 100 && c.size() == 2);
    assert(c.consistent());
}

static void test_capacity_one() {
    LRUCache<int, int> c(1);
    c.put(1, 1);
    c.put(1, 2);                                       // same key still fits
    assert(c.size() == 1 && *c.get(1) == 2);
    c.put(2, 3);                                       // insert evicts the other key
    assert(c.size() == 1 && !c.contains(1) && *c.get(2) == 3);
    assert(c.consistent());
}

static void test_concurrent_access() {
    constexpr int kThreads = 4, kKeys = 200, kOps = 4000;
    LRUCache<int, int> cache(50);
    std::vector<std::thread> pool;
    for (int t = 0; t < kThreads; ++t) {
        pool.emplace_back([&cache, t] {
            std::mt19937 rng(0x9E3779B9u * static_cast<unsigned>(t + 1));
            for (int i = 0; i < kOps; ++i) {
                const int k = static_cast<int>(rng() % kKeys);
                switch (rng() % 3) {
                    case 0: cache.put(k, i); break;
                    case 1: (void)cache.get(k); break;
                    default: (void)cache.erase(k); break;
                }
                assert(cache.size() <= cache.capacity());
                assert(cache.consistent());
            }
        });
    }
    for (auto& th : pool) th.join();
    assert(cache.consistent() && cache.size() <= cache.capacity());
    cache.put(-1, 42);                                 // still usable afterwards
    assert(*cache.get(-1) == 42 && *cache.get(-2) == std::optional<int>{});
}

int main() {
    test_validation_and_miss();
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_capacity_one();
    test_concurrent_access();
    std::puts("All LRU cache tests passed.");
    return 0;
}
