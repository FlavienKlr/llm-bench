// Thread-safe LRU cache (C++17) with unit tests.
// Build: g++ -std=c++17 -pthread lru.cpp
#include <cassert>
#include <atomic>
#include <cstddef>
#include <cstdio>
#include <list>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <class K, class V>
class LruCache {
public:
    explicit LruCache(std::size_t capacity) : capacity_(capacity) {
        if (capacity_ == 0) throw std::invalid_argument("capacity must be positive");
    }

    // Returns false when absent; otherwise copies the value and marks the key most recent.
    bool get(const K& key, V& out) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        order_.splice(order_.begin(), order_, it->second);
        out = it->second->second;
        return true;
    }

    // Inserts or updates in place; evicts the least recently used entry when full.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (auto it = index_.find(key); it != index_.end()) {
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (order_.size() >= capacity_) {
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

    std::size_t size() const { std::lock_guard<std::mutex> lock(mutex_); return index_.size(); }
    bool empty() const { return size() == 0; }

    std::vector<K> mostRecentFirst() const {  // snapshot: most recent -> least recent
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<K> keys;
        keys.reserve(order_.size());
        for (const auto& kv : order_) keys.push_back(kv.first);
        return keys;
    }

private:
    using List = std::list<std::pair<K, V>>;
    const std::size_t capacity_;
    mutable std::mutex mutex_;
    List order_;                                       // front == most recently used
    std::unordered_map<K, typename List::iterator> index_;
};

template <class V>
static std::string view(LruCache<int, V>& c, int key) {  // "get" rendered as a string
    V value{};
    return c.get(key, value) ? std::to_string(value) : std::string("<none>");
}

static void testEvictionOrder() {
    LruCache<int, std::string> c(3);
    assert(c.empty());
    assert(view(c, 7) == "<none>");
    c.put(1, "a"); c.put(2, "b"); c.put(3, "c");        // most->least: 3,2,1
    assert(c.size() == 3);
    c.put(4, "d");                                     // full -> evicts 1
    assert(c.size() == 3);
    auto o = c.mostRecentFirst();
    assert(o.size() == 3 && o[0] == 4 && o[1] == 3 && o[2] == 2);
    assert(view(c, 1) == "<none>" && view(c, 4) == "d");

    LruCache<int, std::string> d(3);                   // reading protects a key
    d.put(1, "a"); d.put(2, "b"); d.put(3, "c");       // 3,2,1
    assert(view(d, 1) == "a");                         // 1,3,2
    d.put(4, "d");                                     // evicts 2
    assert(view(d, 2) == "<none>" && view(d, 1) == "a" && view(d, 3) == "c");

    d.put(1, "A");                                     // update, no growth, no eviction
    assert(d.size() == 3 && view(d, 1) == "A" && view(d, 2) == "<none>");
}

static void testErase() {
    LruCache<int, int> c(4);
    for (int i = 0; i < 4; ++i) c.put(i, i * i);        // 3,2,1,0
    assert(c.size() == 4);
    assert(c.erase(42) == false);
    assert(c.erase(2) == true && c.erase(2) == false);
    assert(c.size() == 3 && view(c, 2) == "<none>");
    assert(view(c, 0) == "0" && view(c, 3) == "9");
    c.put(9, 9);                                       // 9,3,0,1 (room left: no eviction)
    assert(c.size() == 4 && view(c, 9) == "9");
    c.put(8, 8);                                       // evicts least recent (1)
    assert(c.size() == 4 && view(c, 1) == "<none>");
    auto o = c.mostRecentFirst();
    assert(o.size() == 4 && o[0] == 8 && o[1] == 9 && o[2] == 3 && o[3] == 0);
}

static void testCapacityOneAndBadCapacity() {
    LruCache<int, int> c(1);
    c.put(1, 1);
    c.put(2, 2);
    assert(c.size() == 1 && view(c, 1) == "<none>" && view(c, 2) == "2");
    bool threw = false;
    try { LruCache<int, int> zero(0); } catch (const std::invalid_argument&) { threw = true; }
    assert(threw);
}

static void testConcurrentAccess() {
    constexpr int kThreads = 4, kIters = 4000, kKeys = 300;
    LruCache<int, int> cache(50);
    std::atomic<long long> hits{0}, misses{0};
    std::vector<std::thread> threads;
    threads.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t) {
        threads.emplace_back([&cache, &hits, &misses, t] {
            const int base = t * 1000;                 // disjoint key range per thread
            int value = 0;
            for (int i = 0; i < kIters; ++i) {
                const int key = base + i % kKeys;
                cache.put(key, key + i);
                if (cache.get(key, value)) ++hits; else ++misses;      // just written: hit
                if (i % 97 == 0 && !cache.get(base - 1, value)) ++misses;  // never inserted
                if (i % 100 == 0) cache.erase(base - 1);
                (void)cache.size();
                (void)cache.mostRecentFirst();
            }
        });
    }
    for (auto& th : threads) th.join();
    assert(hits.load() == static_cast<long long>(kThreads) * kIters);
    assert(misses.load() == static_cast<long long>(kThreads) * ((kIters - 1) / 97 + 1));
    assert(cache.size() <= 50);
    for (int key : cache.mostRecentFirst()) { int v = 0; assert(cache.get(key, v)); }
}

int main() {
    testEvictionOrder();
    testErase();
    testCapacityOneAndBadCapacity();
    testConcurrentAccess();
    std::printf("all LRU cache tests passed\n");
    return 0;
}
