// Thread-safe LRU cache (C++17): implementation + unit tests.
#include <cassert>
#include <cstddef>
#include <iostream>
#include <list>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Fixed-capacity LRU cache. Every public method holds the same mutex,
// so all operations are linearizable and safe to call from many threads.
template <typename K, typename V>
class LruCache {
public:
    explicit LruCache(std::size_t capacity) : capacity_(capacity) {
        if (capacity == 0) throw std::invalid_argument("LruCache: capacity must be > 0");
    }
    LruCache(const LruCache&) = delete;
    LruCache& operator=(const LruCache&) = delete;

    // Returns the value and marks the key most-recently-used; nullopt on miss.
    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second);   // promote to MRU
        return it->second->second;
    }

    // Insert or update in place; evict the LRU entry if the cache is full.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mu_);
        if (auto it = index_.find(key); it != index_.end()) {  // update: no eviction
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (order_.size() == capacity_) {                      // full -> drop LRU (tail)
            index_.erase(order_.back().first);
            order_.pop_back();
            ++evictions_;
        }
        order_.emplace_front(key, value);                      // front == MRU
        index_.emplace(key, order_.begin());
    }

    // Removes a key; true if it was present.
    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        order_.erase(it->second);
        index_.erase(it);
        return true;
    }

    bool contains(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        return index_.find(key) != index_.end();
    }
    std::vector<K> keys() const {  // MRU -> LRU order (used by tests)
        std::lock_guard<std::mutex> lock(mu_);
        std::vector<K> out;
        out.reserve(order_.size());
        for (const auto& kv : order_) out.push_back(kv.first);
        return out;
    }
    std::size_t size() const { std::lock_guard<std::mutex> l(mu_); return order_.size(); }
    std::size_t capacity() const { return capacity_; }
    std::size_t evictions() const { std::lock_guard<std::mutex> l(mu_); return evictions_; }

private:
    using List = std::list<std::pair<K, V>>;
    List order_;                                                  // front MRU, back LRU
    std::unordered_map<K, typename List::iterator> index_;
    std::size_t capacity_;
    std::size_t evictions_ = 0;
    mutable std::mutex mu_;
};

static void test_eviction_order() {
    LruCache<int, int> c(3);
    c.put(1, 10); c.put(2, 20); c.put(3, 30);
    assert(c.keys() == std::vector<int>({3, 2, 1}));
    assert(c.get(1).value() == 10);                    // 1 becomes MRU
    assert(c.keys() == std::vector<int>({1, 3, 2}));
    c.put(4, 40);                                      // evicts LRU key 2
    assert(c.keys() == std::vector<int>({4, 1, 3}));
    assert(!c.get(2).has_value() && !c.contains(2));
    assert(c.get(1).value() == 10 && c.get(3).value() == 30);
    assert(c.size() == 3 && c.capacity() == 3 && c.evictions() == 1);
    assert(!c.get(99).has_value());
    std::cout << "  eviction order ok\n";
}

static void test_update_existing_key() {
    LruCache<std::string, int> c(2);
    c.put("a", 1); c.put("b", 2);
    c.put("a", 11);                                    // update, not a new entry
    assert(c.size() == 2 && c.evictions() == 0);
    assert(c.get("a").value() == 11);
    assert(c.keys() == std::vector<std::string>({"a", "b"}));
    c.put("c", 3);                                     // evicts LRU "b"
    assert(!c.get("b").has_value() && c.evictions() == 1);
    assert(c.get("a").value() == 11 && c.get("c").value() == 3);
    std::cout << "  update in place ok\n";
}

static void test_erase() {
    LruCache<int, int> c(3);
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    assert(c.erase(2) && c.size() == 2);
    assert(!c.get(2).has_value() && !c.erase(2));
    assert(c.keys() == std::vector<int>({3, 1}));
    c.put(2, 22);                                      // re-insert after erase
    assert(c.keys() == std::vector<int>({2, 3, 1}));
    assert(c.get(2).value() == 22);
    assert(c.erase(1) && c.erase(2) && c.size() == 1);
    assert(c.keys() == std::vector<int>({3}));
    std::cout << "  erase ok\n";
}

static void test_capacity_one_and_bad_capacity() {
    LruCache<int, std::string> c(1);
    c.put(1, "one");
    assert(c.get(1).value() == "one");
    c.put(2, "two");
    assert(c.size() == 1 && !c.get(1).has_value() && c.get(2).value() == "two");
    bool threw = false;
    try { LruCache<int, int> bad(0); } catch (const std::invalid_argument&) { threw = true; }
    assert(threw);
    std::cout << "  capacity edge cases ok\n";
}

static void test_concurrent_access() {
    constexpr std::size_t kCap = 64;
    constexpr int kThreads = 4, kIters = 5000;
    LruCache<int, int> cache(kCap);
    std::vector<std::thread> pool;
    pool.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t) {
        pool.emplace_back([&cache, t] {
            for (int i = 0; i < kIters; ++i) {
                const int key = t * 1000000 + i;       // unique per thread
                cache.put(key, key * 3);
                if (auto v = cache.get(key)) assert(*v == key * 3);  // may be evicted
                cache.erase(key - 1);                  // concurrent deletes
                cache.erase(i % 977);                  // shared-key contention
                (void)cache.size();
            }
        });
    }
    for (auto& th : pool) th.join();
    assert(cache.size() == kCap);                      // capacity respected
    for (int key : cache.keys()) {
        assert(key >= 0 && key < kThreads * 1000000);
        assert(cache.get(key).value_or(-1) == key * 3); // values intact
    }
    assert(cache.evictions() > 0);
    std::cout << "  concurrent access ok\n";
}

int main() {
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_capacity_one_and_bad_capacity();
    test_concurrent_access();
    std::cout << "All LRU cache tests passed.\n";
    return 0;
}
