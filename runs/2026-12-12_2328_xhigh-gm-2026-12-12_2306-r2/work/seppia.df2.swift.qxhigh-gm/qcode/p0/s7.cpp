// Thread-safe LRU cache (C++17) with unit tests.
#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <optional>
#include <random>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>
#include <iostream>

template <typename K, typename V>
class LruCache {
public:
    explicit LruCache(std::size_t capacity) : capacity_(capacity) {
        assert(capacity_ > 0 && "capacity must be positive");
    }

    // Hit: copies the value out and marks the entry most-recently-used.
    // Miss: returns std::nullopt, leaves state untouched.
    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move the node to the front in O(1) (iterator stays valid).
        order_.splice(order_.begin(), order_.splice(it->second, order_), it->second);
        return it->second->second;
    }

    // Inserts or updates; evicts least-recently-used entries if over capacity.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mu_);
        if (auto it = map_.find(key); it != map_.end()) {
            it->second->second = value;
            order_.splice(order_.begin(), order_.splice(it->second, order_), it->second);
            return;
        }
        while (order_.size() >= capacity_) {
            map_.erase(order_.back().first);
            order_.pop_back();
        }
        order_.emplace_front(key, value);
        map_.emplace(key, order_.begin());
    }

    // Returns 1 if an entry was removed, 0 if the key was absent.
    std::size_t erase(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return 0;
        order_.erase(it->second);
        map_.erase(it);
        return 1;
    }

    bool contains(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        return map_.find(key) != map_.end();
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mu_);
        return order_.size();
    }

private:
    using Node = std::pair<K, V>;
    mutable std::mutex mu_;
    std::size_t capacity_;
    std::list<Node> order_;  // front == most recently used
    std::unordered_map<K, typename std::list<Node>::iterator> map_;
};

static void testEvictionOrder() {
    LruCache<std::string, int> c(3);
    c.put("a", 1); c.put("b", 2); c.put("c", 3);
    assert(c.size() == 3);
    assert(c.get("a").value() == 1);      // "a" is now MRU, "b" is LRU
    c.put("d", 4);                        // evicts "b"
    assert(!c.contains("b"));
    assert(c.contains("a") && c.contains("c") && c.contains("d"));
    assert(c.size() == 3);
    c.get("c"); c.put("e", 5);            // "a" is now LRU
    assert(!c.contains("a"));
    assert(!c.get("a").has_value());      // miss on evicted key
}

static void testUpdateExistingKey() {
    LruCache<int, std::string> c(2);
    c.put(1, "one"); c.put(2, "two");
    c.put(1, "uno");                       // update: no growth, becomes MRU
    assert(c.size() == 2);
    assert(c.get(1).value() == "uno");
    c.put(3, "tres");                      // "2" was LRU -> evicted
    assert(c.size() == 2);
    assert(!c.contains(2));
    assert(c.get(1).value() == "uno" && c.get(3).value() == "tres");

    LruCache<int, int> one(1);             // capacity 1 edge case
    one.put(10, 100);
    one.put(20, 200);
    assert(one.size() == 1 && !one.contains(10) && one.get(20).value() == 200);
}

static void testErase() {
    LruCache<int, int> c(3);
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    assert(c.erase(2) == 1);
    assert(!c.contains(2) && c.erase(2) == 0);
    assert(c.size() == 2);
    assert(!c.get(2).has_value());
    c.put(9, 9); c.put(8, 8);              // room for two more now
    assert(c.size() == 3);
    assert(c.contains(1) && c.contains(3) && c.contains(9));
    assert(!c.contains(8));                // 3 was LRU after erase+put order
    (void)c.get(3);
    c.put(7, 7);                           // 1 is LRU -> evicted
    assert(!c.contains(1) && c.contains(9) && c.contains(3) && c.contains(7));
}

static void testConcurrentAccess() {
    constexpr int kThreads = 4, kIters = 20000, kKeys = 300, kCap = 64;
    LruCache<int, int> cache(kCap);
    std::vector<std::thread> workers;
    workers.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t) {
        workers.emplace_back([&cache, t] {
            std::mt19937 rng(0x9E3779B9u + static_cast<unsigned>(t));
            for (int i = 0; i < kIters; ++i) {
                const int key = static_cast<int>(rng() % kKeys);
                switch (rng() % 3) {
                    case 0: cache.put(key, key + t); break;
                    case 1: (void)cache.get(key); break;
                    default: (void)cache.erase(key); break;
                }
            }
        });
    }
    for (auto& w : workers) w.join();
    assert(cache.size() <= static_cast<std::size_t>(kCap));

    for (int k = 0; k < kKeys; ++k) cache.put(k, k);
    assert(cache.size() == static_cast<std::size_t>(kCap));
    for (int k = kKeys - kCap; k < kKeys; ++k) {   // survivors of the last writes
        auto v = cache.get(k);
        assert(v.has_value() && *v == k);
    }
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrentAccess();
    std::cout << "all LRU cache tests passed\n";
}
