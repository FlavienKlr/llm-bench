// Thread-safe LRU cache. Build: g++ -std=c++17 -O2 -pthread lru_cache.cpp
#include <algorithm>
#include <atomic>
#include <cassert>
#include <cstddef>
#include <iostream>
#include <list>
#include <mutex>
#include <optional>
#include <random>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename K, typename V>
class LruCache {
public:
    using Iter = typename std::list<std::pair<K, V>>::iterator;

    explicit LruCache(std::size_t capacity) : capacity_(capacity) {
        assert(capacity > 0 && "LRU capacity must be positive");
    }
    LruCache(const LruCache&) = delete;
    LruCache& operator=(const LruCache&) = delete;

    // Returns the value if present, else nullopt; marks `key` most-recently-used.
    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second);  // front == MRU
        return it->second->second;
    }

    // Inserts or updates `key`; returns the evicted key when capacity is exceeded.
    std::optional<K> put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (auto it = index_.find(key); it != index_.end()) {  // in-place update
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return std::nullopt;
        }
        order_.emplace_front(key, value);
        index_.emplace(key, order_.begin());
        std::optional<K> evicted;
        while (order_.size() > capacity_) {  // evict least-recently-used
            index_.erase(order_.back().first);
            evicted = order_.back().first;
            order_.pop_back();
        }
        return evicted;
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        order_.erase(it->second);
        index_.erase(it);
        return true;
    }

    std::size_t size() const { std::lock_guard<std::mutex> l(m_); return order_.size(); }
    std::size_t capacity() const noexcept { return capacity_; }
    bool contains(const K& key) const {
        std::lock_guard<std::mutex> l(m_);
        return index_.find(key) != index_.end();
    }
    std::vector<K> order() const {  // most-recently-used first
        std::lock_guard<std::mutex> l(m_);
        std::vector<K> out;
        out.reserve(order_.size());
        for (const auto& kv : order_) out.push_back(kv.first);
        return out;
    }

private:
    const std::size_t capacity_;
    mutable std::mutex m_;
    std::list<std::pair<K, V>> order_;  // front = MRU, back = LRU
    std::unordered_map<K, Iter> index_;
};

static void testEvictionOrder() {
    LruCache<int, std::string> c(3);
    assert(c.capacity() == 3);
    c.put(1, "one"); c.put(2, "two"); c.put(3, "three");
    assert(c.size() == 3 && !c.contains(4));
    assert(c.get(1).value() == "one");            // 1 -> MRU, so 2 is LRU
    auto ev = c.put(4, "four");
    assert(ev && *ev == 2 && !c.contains(2));
    assert(c.order() == std::vector<int>({4, 1, 3}));
    c.put(5, "five");                             // evicts 3
    assert(!c.contains(3) && c.size() == 3);
    assert(c.get(4));                             // 4 -> MRU
    c.put(6, "six");                             // evicts 1
    assert(!c.contains(1) && c.size() == 3);
    assert(c.order() == std::vector<int>({6, 4, 5}));
}

static void testUpdateExistingKey() {
    LruCache<int, int> c(2);
    assert(!c.put(1, 10) && !c.put(2, 20));
    assert(!c.put(1, 11));                        // update: no eviction
    assert(c.size() == 2 && c.get(1).value() == 11);
    assert(c.order() == std::vector<int>({1, 2}));
    assert(!c.put(2, 22) && c.order() == std::vector<int>({2, 1}));
    auto ev = c.put(3, 30);                       // 1 is LRU -> evicted
    assert(ev && *ev == 1 && !c.contains(1) && !c.get(1));
    assert(c.get(2).value() == 22 && c.get(3).value() == 30);
}

static void testErase() {
    LruCache<std::string, int> c(3);
    c.put("a", 1); c.put("b", 2); c.put("c", 3);
    assert(!c.erase("missing"));
    assert(c.erase("b") && !c.contains("b") && !c.get("b") && c.size() == 2);
    assert(c.erase("a"));                         // erase MRU; "c" now front
    assert(c.order() == std::vector<std::string>({"c"}));
    c.put("d", 4);                                // size 2 < 3: no eviction
    c.put("e", 5);                                // size 3 == 3: still none
    assert(c.size() == 3 && c.order() == std::vector<std::string>({"e", "d", "c"}));
    auto ev = c.put("f", 6);                      // evicts LRU "c"
    assert(ev && *ev == "c" && !c.contains("c"));
    assert(c.order() == std::vector<std::string>({"f", "e", "d"}));
    assert(c.erase("f") && c.erase("e") && c.erase("d"));
    assert(c.size() == 0 && !c.get("d"));
}

static void testCapacityOne() {
    LruCache<int, int> c(1);
    c.put(1, 100);
    auto ev = c.put(2, 200);
    assert(ev && *ev == 1 && c.size() == 1 && !c.contains(1));
    assert(c.get(2).value() == 200);
    assert(!c.put(2, 201) && c.get(2).value() == 201 && c.size() == 1);
}

static void testConcurrentAccess() {
    constexpr int kThreads = 4, kOps = 2000, kKeys = 400;
    constexpr std::size_t kCap = 50;
    LruCache<int, int> c(kCap);
    std::atomic<long> hits{0};
    std::vector<std::thread> pool;
    pool.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t) {
        pool.emplace_back([&c, &hits, t] {
            std::mt19937 rng(0x9E3779B9u + static_cast<unsigned>(t));
            for (int i = 0; i < kOps; ++i) {
                const int key = static_cast<int>(rng() % kKeys);
                switch (i % 4) {
                    case 0: if (c.get(key).has_value()) ++hits; break;
                    case 1: case 2: c.put(key, i); break;
                    default: c.erase(key); break;
                }
            }
        });
    }
    for (auto& th : pool) th.join();
    assert(c.size() <= kCap);
    const auto keys = c.order();
    assert(keys.size() == c.size());
    assert(std::adjacent_find(keys.begin(), keys.end()) == keys.end());  // unique keys
    for (int k : keys) assert(c.contains(k));
    assert(hits.load() > 0);
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testCapacityOne();
    testConcurrentAccess();
    std::cout << "All LRU cache tests passed.\n";
}
