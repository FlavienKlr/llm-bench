// Thread-safe LRU cache template + self-checking unit tests.
// g++ -std=c++17 -pthread -O2 lru.cpp -o lru && ./lru
#include <cassert>
#include <cstddef>
#include <iostream>
#include <iterator>
#include <list>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename K, typename V>
class LruCache {
  public:
    using List = std::list<std::pair<K, V>>;  // front == most recently used

    explicit LruCache(std::size_t capacity) : capacity_(capacity) {}

    // K and V must be copyable. get()/put() both mutate recency order, so the
    // lock is exclusive even for reads; a shared_mutex would add nothing here.

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> g(mtx_);
        auto it = index_.find(key);
        if (it == index_.end()) return std::nullopt;
        entries_.splice(entries_.begin(), entries_, it->second);  // mark MRU
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> g(mtx_);
        if (auto it = index_.find(key); it != index_.end()) {  // update in place
            it->second->second = value;
            entries_.splice(entries_.begin(), entries_, it->second);
            return;
        }
        if (capacity_ == 0) return;  // zero capacity stores nothing
        entries_.emplace_front(key, value);
        index_.emplace(key, entries_.begin());
        while (entries_.size() > capacity_) {  // evict LRU == list back
            auto victim = std::prev(entries_.end());
            index_.erase(victim->first);
            entries_.erase(victim);
            ++evictions_;
        }
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> g(mtx_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        entries_.erase(it->second);
        index_.erase(it);
        return true;
    }

    bool contains(const K& key) { std::lock_guard<std::mutex> g(mtx_); return index_.count(key) != 0; }
    std::size_t size() const { std::lock_guard<std::mutex> g(mtx_); return index_.size(); }
    std::size_t evictions() const { std::lock_guard<std::mutex> g(mtx_); return evictions_; }

    std::vector<K> order() const {  // MRU -> LRU; used by the tests
        std::lock_guard<std::mutex> g(mtx_);
        std::vector<K> out;
        out.reserve(entries_.size());
        for (const auto& e : entries_) out.push_back(e.first);
        return out;
    }

  private:
    const std::size_t capacity_;
    mutable std::mutex mtx_;
    List entries_;
    std::unordered_map<K, typename List::iterator> index_;
    std::size_t evictions_ = 0;
};

static void testEvictionOrder() {
    LruCache<int, std::string> c(3);
    c.put(1, "one"); c.put(2, "two"); c.put(3, "three");
    assert(c.order() == std::vector<int>({3, 2, 1}));
    assert(c.get(1).value() == "one");                     // 1 becomes MRU
    assert(c.order() == std::vector<int>({1, 3, 2}));
    c.put(4, "four");                                      // evicts LRU key 2
    assert(c.order() == std::vector<int>({4, 1, 3}));
    assert(c.size() == 3 && c.evictions() == 1);
    assert(!c.get(2).has_value() && c.get(4).value() == "four");
}

static void testUpdateExistingKey() {
    LruCache<std::string, int> c(2);
    c.put("a", 1); c.put("b", 2);
    c.put("a", 42);                    // update: no growth, refreshes recency
    assert(c.size() == 2 && c.evictions() == 0);
    assert(c.get("a").value() == 42 && c.contains("a"));
    assert(c.order() == std::vector<std::string>({"a", "b"}));
    c.put("c", 3);                     // "b" is now the LRU victim
    assert(c.order() == std::vector<std::string>({"c", "a"}));
    assert(!c.contains("b") && c.evictions() == 1);
}

static void testErase() {
    LruCache<int, int> c(4);
    for (int i = 0; i < 4; ++i) c.put(i, i * 10);          // MRU->LRU: 3,2,1,0
    assert(c.erase(2) && !c.erase(2));                     // second erase misses
    assert(c.size() == 3 && !c.contains(2));
    c.put(2, 99);                                          // re-insert: 2,3,1,0
    assert(c.get(2).value() == 99 && c.size() == 4);
    c.put(5, 50);                                          // evicts 0 (the LRU)
    assert(!c.contains(0) && c.contains(1) && c.contains(3));
    assert(c.evictions() == 1);
}

static void testEdgeCapacities() {
    LruCache<int, int> one(1);
    one.put(1, 1); one.put(2, 2);
    assert(one.size() == 1 && one.get(2).value() == 2 && !one.contains(1));
    one.put(2, 7);
    assert(one.size() == 1 && one.get(2).value() == 7 && one.evictions() == 1);
    LruCache<int, int> zero(0);
    zero.put(1, 1);
    assert(zero.size() == 0 && !zero.contains(1) && zero.get(1) == std::nullopt);
}

static void testConcurrentAccess() {
    constexpr int kThreads = 4, kIters = 2000;
    constexpr std::size_t kTotal = std::size_t(kThreads) * std::size_t(kIters);

    {   // Phase 1: disjoint key ranges, cache big enough for zero eviction.
        LruCache<std::size_t, std::size_t> cache(kTotal);
        std::vector<std::thread> ts;
        for (int t = 0; t < kThreads; ++t)
            ts.emplace_back([&cache, t] {
                for (int i = 0; i < kIters; ++i) {
                    std::size_t key = std::size_t(t) * std::size_t(kIters) + std::size_t(i);
                    cache.put(key, key * 3);
                    std::optional<std::size_t> v = cache.get(key);
                    assert(v.has_value() && v.value() == key * 3);
                }
            });
        for (auto& th : ts) th.join();
        assert(cache.size() == kTotal && cache.evictions() == 0);
        for (int t = 0; t < kThreads; ++t)
            for (int i = 0; i < kIters; ++i) {
                std::size_t key = std::size_t(t) * std::size_t(kIters) + std::size_t(i);
                assert(cache.get(key).value() == key * 3);
            }
        assert(!cache.get(kTotal).has_value());
    }

    {   // Phase 2: tiny cache, all threads on one key space -> eviction races.
        constexpr std::size_t kCap = 16;
        LruCache<std::size_t, std::size_t> cache(kCap);
        std::vector<std::thread> ts;
        for (int t = 0; t < kThreads; ++t)
            ts.emplace_back([&cache, t] {
                unsigned long long s = 1234567ULL + 7919ULL * t;
                for (int i = 0; i < 20000; ++i) {
                    s = s * 6364136223846793005ULL + 1442695040888963407ULL;
                    std::size_t key = (s >> 33) % 200;
                    switch ((s >> 16) % 3) {
                        case 0: cache.put(key, key); break;
                        case 1: cache.get(key); break;
                        default: cache.erase(key); break;
                    }
                    assert(cache.size() <= kCap);
                }
            });
        for (auto& th : ts) th.join();
        assert(cache.size() <= kCap && cache.evictions() > 0);
    }
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testEdgeCapacities();
    testConcurrentAccess();
    std::cout << "all tests passed\n";
}
