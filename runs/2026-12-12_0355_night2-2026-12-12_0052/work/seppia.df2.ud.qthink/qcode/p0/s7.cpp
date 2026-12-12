// Thread-safe LRU cache (C++17). Requirements: std::hash<Key>, Key comparable.
#include <atomic>
#include <cassert>
#include <cstddef>
#include <iostream>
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

template <typename Key, typename Value>
class LruCache {
public:
    explicit LruCache(std::size_t capacity) : capacity_(capacity) {
        if (capacity == 0) throw std::invalid_argument("LruCache: capacity must be > 0");
    }
    LruCache(const LruCache&) = delete;
    LruCache& operator=(const LruCache&) = delete;

    // Returns a copy of the stored value and marks the key most-recently-used.
    std::optional<Value> get(const Key& key) {
        std::lock_guard<std::mutex> g(m_);
        auto it = idx_.find(key);
        if (it == idx_.end()) return std::nullopt;
        items_.splice(items_.begin(), items_, it->second);
        return it->second->second;
    }

    // Same, but writes into 'out' and returns false when the key is absent.
    bool get(const Key& key, Value& out) {
        auto v = get(key);
        if (!v) return false;
        out = std::move(*v);
        return true;
    }

    // Inserts or overwrites; overwriting updates the value and the recency.
    // Evicts the least-recently-used entry when the capacity is exceeded.
    void put(Key key, Value value) {
        std::lock_guard<std::mutex> g(m_);
        if (auto it = idx_.find(key); it != idx_.end()) {
            it->second->second = std::move(value);
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        items_.emplace_front(std::move(key), std::move(value));
        idx_.emplace(items_.front().first, items_.begin());
        if (items_.size() > capacity_) {
            auto lru = std::prev(items_.end());
            idx_.erase(lru->first);
            items_.erase(lru);
        }
    }

    bool erase(const Key& key) {
        std::lock_guard<std::mutex> g(m_);
        auto it = idx_.find(key);
        if (it == idx_.end()) return false;
        items_.erase(it->second);
        idx_.erase(it);
        return true;
    }

    std::size_t size() const { std::lock_guard<std::mutex> g(m_); return items_.size(); }
    std::size_t capacity() const noexcept { return capacity_; }
    bool empty() const { return size() == 0; }

    // Keys most-recently-used first; inspection only, does not change recency.
    std::vector<Key> order() const {
        std::lock_guard<std::mutex> g(m_);
        std::vector<Key> out;
        out.reserve(items_.size());
        for (const auto& kv : items_) out.push_back(kv.first);
        return out;
    }

private:
    mutable std::mutex m_;
    std::list<std::pair<Key, Value>> items_;  // front = MRU, back = LRU
    std::unordered_map<Key, typename std::list<std::pair<Key, Value>>::iterator> idx_;
    std::size_t capacity_;
};

static void test_basic_get_put() {
    LruCache<std::string, int> c(4);
    assert(c.empty() && c.size() == 0 && c.capacity() == 4);
    assert(!c.get("nope").has_value());
    int v = -1;
    assert(!c.get("nope", v) && v == -1);
    c.put("a", 1);
    c.put("b", 2);
    assert(c.size() == 2 && c.get("a", v) && v == 1 && *c.get("b") == 2);
    bool threw = false;
    try { LruCache<int, int> bad(0); } catch (const std::invalid_argument&) { threw = true; }
    assert(threw);
}

static void test_eviction_order() {
    LruCache<std::string, int> c(3);
    c.put("a", 1); c.put("b", 2); c.put("c", 3);
    assert((c.order() == std::vector<std::string>{"c", "b", "a"}));
    assert(*c.get("a") == 1);                                  // "a" becomes MRU
    assert((c.order() == std::vector<std::string>{"a", "c", "b"}));
    c.put("d", 4);                                             // evicts LRU "b"
    assert(!c.get("b").has_value() && c.size() == 3);
    assert((c.order() == std::vector<std::string>{"d", "a", "c"}));
    c.put("e", 5);                                             // evicts "c"
    assert(!c.get("c").has_value() && *c.get("e") == 5);
    LruCache<int, int> one(1);                                 // capacity 1
    one.put(7, 7); one.put(8, 8);
    assert(one.size() == 1 && !one.get(7).has_value() && *one.get(8) == 8);
}

static void test_update_existing_key() {
    LruCache<int, std::string> c(2);
    c.put(1, "one"); c.put(2, "two");
    c.put(1, "uno");                                           // update: no growth
    assert(c.size() == 2 && *c.get(1) == "uno");
    assert((c.order() == std::vector<int>{1, 2}));             // updated key is MRU
    c.put(3, "tres");                                          // evicts "two"
    assert(!c.get(2).has_value() && c.size() == 2);
    assert((c.order() == std::vector<int>{3, 1}));
}

static void test_erase() {
    LruCache<int, int> c(3);
    for (int i = 0; i < 3; ++i) c.put(i, i * 10);
    assert(c.size() == 3 && c.erase(1) && c.size() == 2);
    assert(!c.get(1).has_value() && !c.erase(1) && !c.erase(99));
    assert(c.size() == 2 && (c.order() == std::vector<int>{2, 0}));
    c.erase(0); c.erase(2);
    assert(c.empty() && c.order().empty());
    c.put(5, 50);                                              // reusable after erase
    assert(*c.get(5) == 50 && c.size() == 1);
}

static void test_concurrent_access() {
    constexpr int kThreads = 4, kPer = 200, kIters = 3000, kBase = 100000;
    LruCache<int, int> cache(2048);                             // large: no eviction
    std::vector<std::thread> pool;
    for (int t = 0; t < kThreads; ++t)                          // mixed put/get/erase
        pool.emplace_back([&cache, t] {
            std::mt19937 rng(1234u + static_cast<unsigned>(t));
            for (int i = 0; i < kIters; ++i) {
                const int key = static_cast<int>(rng() % 500);
                switch (rng() % 3) {
                    case 0: cache.put(key, i); break;
                    case 1: { int x = 0; cache.get(key, x); break; }
                    default: cache.erase(key); break;
                }
            }
        });
    for (auto& th : pool) th.join();
    assert(cache.size() <= 500);
    const std::size_t before = cache.size();
    std::atomic<int> violations{0};                             // disjoint key ranges
    for (int t = 0; t < kThreads; ++t)
        pool.emplace_back([&cache, &violations, t] {
            for (int k = 0; k < kPer; ++k) {
                const int key = kBase + t * kPer + k;
                cache.put(key, key);
                int got = -1;
                if (!cache.get(key, got) || got != key) violations.fetch_add(1);
            }
        });
    for (std::size_t i = 0; i < pool.size(); ++i) pool[i].join();
    assert(violations.load() == 0);
    assert(cache.size() == before + static_cast<std::size_t>(kThreads * kPer));
}

int main() {
    test_basic_get_put();
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_concurrent_access();
    std::cout << "all LRU cache tests passed\n";
    return 0;
}
