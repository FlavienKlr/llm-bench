// Thread-safe LRU cache (C++17) with unit tests.  Build & run:
//   g++ -std=c++17 -O2 -pthread lru.cpp -o lru && ./lru
#include <algorithm>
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
    using size_type = std::size_t;

    explicit LruCache(size_type capacity) : capacity_(capacity) {
        if (capacity_ == 0) throw std::invalid_argument("LruCache: capacity must be > 0");
    }
    LruCache(const LruCache&) = delete;
    LruCache& operator=(const LruCache&) = delete;

    std::optional<Value> get(const Key& key) {          // nullopt on miss; marks MRU
        std::lock_guard<std::mutex> g(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return std::nullopt;
        entries_.splice(entries_.begin(), entries_, it->second);
        return it->second->second;                      // copy of the value
    }

    bool get(const Key& key, Value& out) {              // true on hit
        auto hit = get(key);
        if (!hit.has_value()) return false;
        out = std::move(*hit);
        return true;
    }

    void put(Key key, Value value) {                    // insert or update
        std::lock_guard<std::mutex> g(mutex_);
        if (auto it = index_.find(key); it != index_.end()) {
            it->second->second = std::move(value);
            entries_.splice(entries_.begin(), entries_, it->second);
            return;
        }
        if (entries_.size() >= capacity_) {             // evict LRU (list back)
            index_.erase(entries_.back().first);
            entries_.pop_back();
        }
        entries_.emplace_front(std::move(key), std::move(value));
        index_.emplace(entries_.front().first, entries_.begin());
    }

    bool erase(const Key& key) {
        std::lock_guard<std::mutex> g(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        entries_.erase(it->second);
        index_.erase(it);
        return true;
    }

    void clear() { std::lock_guard<std::mutex> g(mutex_); entries_.clear(); index_.clear(); }
    bool empty() const { std::lock_guard<std::mutex> g(mutex_); return index_.empty(); }
    size_type size() const { std::lock_guard<std::mutex> g(mutex_); return index_.size(); }
    size_type capacity() const { return capacity_; }
    bool contains(const Key& key) const {
        std::lock_guard<std::mutex> g(mutex_);
        return index_.find(key) != index_.end();
    }
    std::vector<Key> order() const {                    // MRU first (test helper)
        std::lock_guard<std::mutex> g(mutex_);
        std::vector<Key> keys; keys.reserve(entries_.size());
        for (const auto& e : entries_) keys.push_back(e.first);
        return keys;
    }

private:
    mutable std::mutex mutex_;
    std::size_t capacity_;
    std::list<std::pair<Key, Value>> entries_;         // front == most recently used
    std::unordered_map<Key, typename std::list<std::pair<Key, Value>>::iterator> index_;
};

static void testEvictionOrder() {
    LruCache<int, std::string> c(3);
    c.put(1, "one"); c.put(2, "two"); c.put(3, "three");
    assert(c.size() == 3 && c.capacity() == 3);
    auto v = c.get(1);                                  // 1 -> MRU, so 2 is LRU
    assert(v.has_value() && *v == "one");
    assert(c.order() == (std::vector<int>{1, 3, 2}));
    c.put(4, "four");                                   // evicts 2
    assert(c.size() == 3 && !c.contains(2) && c.get(2) == std::nullopt);
    assert(c.contains(1) && c.contains(3) && c.contains(4));
    assert(c.order() == (std::vector<int>{4, 1, 3}));
    c.get(3); c.put(5, "five");                         // evicts 1
    assert(!c.contains(1) && c.contains(3) && c.contains(4) && c.contains(5));

    LruCache<int, int> tiny(1);                         // capacity 1: every put evicts
    tiny.put(7, 70); tiny.put(8, 80);
    assert(tiny.size() == 1 && !tiny.contains(7) && tiny.get(8).value() == 80);
    bool threw = false;
    try { LruCache<int, int> bad(0); } catch (const std::invalid_argument&) { threw = true; }
    assert(threw);
}

static void testUpdateExistingKey() {
    LruCache<int, int> c(2);
    c.put(1, 10); c.put(2, 20);
    c.put(1, 11);                                       // in-place update, no growth
    assert(c.size() == 2 && c.order() == (std::vector<int>{1, 2}));
    auto v = c.get(1);
    assert(v.has_value() && *v == 11);
    c.put(3, 30);                                       // 1 is MRU, so 2 is evicted
    assert(c.contains(1) && c.contains(3) && !c.contains(2));
    c.put(1, 99);
    assert(c.size() == 2 && c.get(1).value() == 99);
    int out = -1;
    assert(c.get(1, out) && out == 99);
    assert(!c.get(404, out));
    c.clear();
    assert(c.empty() && c.size() == 0 && !c.contains(1));
}

static void testErase() {
    LruCache<int, int> c(4);
    for (int i = 0; i < 4; ++i) c.put(i, i * i);
    assert(c.size() == 4 && !c.empty());
    assert(c.erase(2) && c.size() == 3);                // erase existing key
    assert(!c.erase(2) && c.size() == 3);               // erase missing key
    assert(!c.contains(2) && c.get(2) == std::nullopt);
    assert(c.contains(0) && c.contains(1) && c.contains(3));
    c.erase(0); c.erase(1); c.erase(3);
    assert(c.empty());
    c.put(10, 100); c.put(11, 110); c.put(12, 120);     // refills after full erase
    assert(c.order() == (std::vector<int>{12, 11, 10}));
    c.erase(12);
    assert(c.order() == (std::vector<int>{11, 10}));    // remaining LRU order intact
    c.put(13, 130); c.put(14, 140);
    assert(c.size() == 4);
    c.put(15, 150);                                     // evicts LRU == 10
    assert(!c.contains(10) && c.contains(11) && c.contains(15));
}

static void testConcurrentAccess() {
    constexpr std::size_t kCapacity = 50, kKeys = 100;
    constexpr int kOps = 20000, kThreads = 4;
    LruCache<int, int> cache(kCapacity);
    std::vector<std::thread> pool;
    std::atomic<long long> hits{0}, misses{0}, erases{0};
    std::vector<long long> getsPerThread(kThreads, 0);

    for (int t = 0; t < kThreads; ++t) {
        pool.emplace_back([&, t] {
            std::mt19937 rng(static_cast<unsigned>(t) * 2654435761u + 12345u);
            long long localGets = 0;
            for (int i = 0; i < kOps; ++i) {
                const int key = static_cast<int>(rng() % kKeys);
                switch (rng() % 4) {
                    case 0: case 1: cache.put(key, key * 10 + t); break;
                    case 2: { ++localGets;
                              if (cache.get(key).has_value()) ++hits; else ++misses; break; }
                    default:       if (cache.erase(key)) ++erases; break;
                }
                if (i % 2000 == 0) assert(cache.size() <= kCapacity);   // invariant
            }
            getsPerThread[t] = localGets;
        });
    }
    for (auto& th : pool) th.join();

    auto order = cache.order();                          // container/iterator agreement
    assert(order.size() == cache.size() && cache.size() <= kCapacity);
    std::sort(order.begin(), order.end());
    assert(std::adjacent_find(order.begin(), order.end()) == order.end());
    long long total = 0;
    for (long long g : getsPerThread) total += g;
    assert(hits.load() + misses.load() == total);        // no lost updates
    std::cout << "concurrent: hits=" << hits << " misses=" << misses
              << " erases=" << erases << " size=" << cache.size() << '\n';
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrentAccess();
    std::cout << "All LruCache tests passed.\n";
    return 0;
}
