// Thread-safe LRU cache template (C++17): O(1) get/put/erase, LRU eviction.
#include <atomic>
#include <cassert>
#include <cstddef>
#include <cstdio>
#include <list>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename K, typename V>
class LruCache {
public:
    using List = std::list<std::pair<K, V>>;   // front == most recently used
    explicit LruCache(std::size_t capacity = 16) : capacity_(capacity) {}

    LruCache(const LruCache&) = delete;
    LruCache& operator=(const LruCache&) = delete;

    // Returns false when the key is absent; a hit refreshes recency.
    bool get(const K& key, V& out) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        order_.splice(order_.begin(), order_, it->second);
        out = it->second->second;
        return true;
    }

    // True when a new entry was inserted, false on update or zero capacity.
    bool put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (capacity_ == 0) return false;
        auto it = index_.find(key);
        if (it != index_.end()) {                      // update existing key
            it->second->second = value;
            order_.splice(order_.begin(), order_.insert(order_.end()), it->second);
            return false;
        }
        while (order_.size() >= capacity_) {           // evict least recently used
            index_.erase(order_.back().first);
            order_.pop_back();
        }
        order_.emplace_front(key, value);
        index_.emplace(key, order_.begin());
        return true;
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        order_.erase(it->second);
        index_.erase(it);
        return true;
    }

    bool contains(const K& key) const {
        std::lock_guard<std::mutex> lock(mutex_);
        return index_.find(key) != index_.end();
    }

    std::size_t size() const { std::lock_guard<std::mutex> l(mutex_); return order_.size(); }
    std::size_t capacity() const { return capacity_; }
    bool empty() const { return size() == 0; }

    void clear() {
        std::lock_guard<std::mutex> lock(mutex_);
        order_.clear();
        index_.clear();
    }

    // Defensive copy of all live entries, most recently used first.
    std::vector<std::pair<K, V>> snapshot() const {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<std::pair<K, V>> out(order_.begin(), order_.end());
        return out;
    }

    std::vector<K> keysInMruOrder() const {
        std::vector<K> keys;
        for (const auto& kv : snapshot()) keys.push_back(kv.first);
        return keys;
    }

private:
    std::size_t capacity_;
    List order_;
    std::unordered_map<K, typename List::iterator> index_;
    mutable std::mutex mutex_;
};

// Every stored value is key * 7, so any read must agree with that mapping.
template <typename C>
static void checkGet(C& c, int key, std::atomic<int>& errors) {
    int v = 0;
    if (c.get(key, v) && v != key * 7) ++errors;
}

static void testEvictionOrder() {
    LruCache<std::string, int> s(2);
    int v = 0;
    assert(!s.get("nope", v) && !s.contains("x"));
    assert(s.put("a", 1) && !s.put("a", 42));          // insert, then update in place
    assert(s.size() == 1 && s.get("a", v) && v == 42);
    s.put("b", 2);
    assert(s.keysInMruOrder() == std::vector<std::string>{"b", "a"});
    LruCache<int, int> c(3);
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    assert(c.get(1, v) && v == 1);                     // MRU: 1, 3, 2
    assert(c.put(4, 4));                               // evicts LRU key 2
    assert(!c.contains(2) && c.keysInMruOrder() == std::vector<int>{4, 1, 3});
    assert(c.get(1, v));                               // MRU: 1, 4, 3
    assert(c.put(5, 5) && !c.contains(3));
    assert(c.size() == 3 && c.get(4, v) && c.get(5, v));
    LruCache<int, int> one(1);                         // capacity 1
    one.put(1, 1); one.put(2, 2);
    assert(one.size() == 1 && one.keysInMruOrder() == std::vector<int>{2});
    LruCache<int, int> zero(0);                        // degenerate capacity
    assert(!zero.put(1, 1) && zero.empty() && !zero.contains(1));
}

static void testUpdatesAndErase() {
    LruCache<int, int> c(2);
    int v = 0;
    assert(c.empty() && !c.erase(7));
    c.put(1, 1); c.put(2, 2);
    assert(!c.put(1, 10) && c.size() == 2 && c.contains(2));   // update, no eviction
    c.put(3, 3);                                               // evicts LRU key 2
    assert(!c.contains(2) && c.keysInMruOrder() == std::vector<int>{3, 1});
    assert(c.get(1, v) && v == 10);
    assert(c.erase(3) && !c.erase(3));
    assert(c.size() == 1 && !c.contains(3) && !c.get(3, v));
    c.put(4, 4);                                                // erase freed a slot
    assert(c.size() == 2 && c.contains(1) && c.contains(4));
    c.clear();
    assert(c.empty() && c.size() == 0 && !c.erase(1));
}

static void testConcurrentAccess() {
    constexpr int kThreads = 4, kOps = 3000;
    constexpr std::size_t kCap = 256;
    std::atomic<int> errors{0};
    // Phase 1: four threads on disjoint key ranges; cache must end up exactly full.
    LruCache<int, int> cache(kCap);
    std::vector<std::thread> pool;
    for (int t = 0; t < kThreads; ++t)
        pool.emplace_back([&cache, &errors, t] {
            for (int i = 0; i < kOps; ++i) {
                const int key = (t + 1) * 100000 + (i % 2000);
                cache.put(key, key * 7);
                if (i % 3 == 0) checkGet(cache, key, errors);
                if (i % 7 == 0) {                       // contended keys, all threads
                    cache.put(i % 64, (i % 64) * 7);
                    checkGet(cache, i % 64, errors);
                }
            }
        });
    for (auto& th : pool) th.join();
    assert(errors.load() == 0 && cache.size() == kCap);
    // Phase 2: four threads hammer one hot key space, mixing put/get/erase.
    LruCache<int, int> hot(16);
    std::vector<std::thread> pool2;
    for (int t = 0; t < kThreads; ++t)
        pool2.emplace_back([&hot, &errors, t] {
            std::mt19937 rng(11u + static_cast<unsigned>(t));
            for (int i = 0; i < kOps; ++i) {
                const int key = static_cast<int>(rng() % 64);
                const int op = static_cast<int>(rng() % 3);
                if (op == 0) hot.put(key, key * 7);
                else if (op == 1) hot.erase(key);
                else checkGet(hot, key, errors);
            }
        });
    for (auto& th : pool2) th.join();
    const auto snap = hot.snapshot();
    assert(errors.load() == 0 && snap.size() <= 16);
    for (const auto& kv : snap) assert(kv.second == kv.first * 7);
}

int main() {
    testEvictionOrder();
    testUpdatesAndErase();
    testConcurrentAccess();
    std::puts("all LRU cache tests passed");
    return 0;
}
