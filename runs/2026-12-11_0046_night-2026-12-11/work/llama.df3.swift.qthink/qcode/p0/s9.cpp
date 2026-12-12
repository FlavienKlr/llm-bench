// Thread-safe LRU cache (C++17) with get/put/erase + capacity eviction, plus tests.
#include <cassert>
#include <cstddef>
#include <cstdio>
#include <iterator>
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

template <typename K, typename V>
class LRUCache {
  public:
    explicit LRUCache(std::size_t cap) : capacity_(cap) {
        if (cap == 0) throw std::invalid_argument("capacity must be positive");
    }
    LRUCache(const LRUCache&) = delete;
    LRUCache& operator=(const LRUCache&) = delete;

    // Insert or update; evicts the least recently used entry when full.
    void put(const K& k, const V& v) {
        std::lock_guard<std::mutex> g(mx_);
        if (auto it = map_.find(k); it != map_.end()) {
            it->second->second = v;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        if (map_.size() == capacity_) { map_.erase(lru_->first); items_.erase(lru_); }
        items_.push_front(std::make_pair(k, v));
        map_.emplace(k, items_.begin());
        lru_ = std::prev(items_.end());
    }

    std::optional<V> get(const K& k) {
        std::lock_guard<std::mutex> g(mx_);
        auto it = map_.find(k);
        if (it == map_.end()) return std::nullopt;
        items_.splice(items_.begin(), items_, it->second);
        return it->second->second;
    }

    bool erase(const K& k) {
        std::lock_guard<std::mutex> g(mx_);
        auto it = map_.find(k);
        if (it == map_.end()) return false;
        if (it->second == std::prev(items_.end())) {
            auto nxt = std::next(it->second);
            lru_ = (nxt == items_.end()) ? items_.end() : nxt;
        }
        items_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() { std::lock_guard<std::mutex> g(mx_); return map_.size(); }
    std::size_t capacity() const { return capacity_; }
    std::vector<K> order() {  // most-recently-used first (diagnostics/tests)
        std::lock_guard<std::mutex> g(mx_);
        std::vector<K> out;
        out.reserve(map_.size());
        for (const auto& e : items_) out.push_back(e.first);
        return out;
    }

  private:
    using Entry = std::pair<K, V>;
    using ListIt = typename std::list<Entry>::iterator;
    std::mutex mx_;
    std::list<Entry> items_;          // front = most recently used
    std::unordered_map<K, ListIt> map_;
    ListIt lru_ = items_.end();
    std::size_t capacity_;
};

static void testEvictionOrder() {
    LRUCache<int, std::string> c(3);
    c.put(1, "one"); c.put(2, "two"); c.put(3, "three");
    assert(c.order() == std::vector<int>({1, 2, 3}));
    c.get(2);                                     // 2 becomes MRU, so 3 is LRU
    c.put(4, "four");                             // evicts 3
    assert(!c.get(3).has_value() && c.size() == 3);
    assert(c.order() == std::vector<int>({4, 2, 1}));
    assert(c.get(1) == std::optional<std::string>("one"));
    assert(c.get(2) == std::optional<std::string>("two"));
    assert(c.capacity() == 3);
    LRUCache<int, int> one(1);                    // every insert evicts the only entry
    one.put(7, 70); one.put(8, 80);
    assert(!one.get(7).has_value() && one.get(8) == std::optional<int>(80));
}

static void testUpdateRefreshesRecency() {
    LRUCache<int, int> c(2);
    c.put(1, 10); c.put(2, 20);
    c.put(1, 11);                                 // overwrite: size unchanged
    assert(c.size() == 2 && c.get(1) == std::optional<int>(11));
    c.put(3, 30);                                 // must evict 2, not 1
    assert(!c.get(2).has_value() && c.get(1) == std::optional<int>(11));
    c.put(1, 12); c.put(1, 13);
    assert(c.size() == 2 && c.order().front() == 1 && c.get(1) == std::optional<int>(13));
}

static void testErase() {
    LRUCache<int, int> c(3);
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    assert(c.erase(2) && c.size() == 2);
    assert(!c.get(2).has_value() && !c.erase(2) && !c.erase(99));
    assert(c.order() == std::vector<int>({1, 3}));
    c.put(2, 22);                                 // freed slot: no eviction
    assert(c.get(2) == std::optional<int>(22) && c.size() == 3);
    c.erase(3);                                   // remove LRU entry
    assert(c.order() == std::vector<int>({2, 1}));
    c.put(4, 4); c.put(5, 5);                     // evicts 1, then 2
    assert(!c.get(1).has_value() && !c.get(2).has_value());
    assert(c.get(4) == std::optional<int>(4) && c.get(5) == std::optional<int>(5));
    c.erase(4); c.erase(5);
    assert(c.size() == 0 && c.order().empty());
    c.put(9, 9);                                  // still usable after full drain
    assert(c.get(9) == std::optional<int>(9));
    LRUCache<int, int> d(2);
    d.put(1, 1); d.put(2, 2);
    d.erase(2);                                   // erase MRU: LRU becomes 1
    d.put(3, 3);
    assert(d.size() == 2 && d.get(1) == std::optional<int>(1));
    assert(d.order() == std::vector<int>({3, 1}));
}

static void testConcurrentAccess() {
    constexpr int kThreads = 4, kKeys = 40, kIters = 5000;
    LRUCache<int, int> cache(16);
    for (int i = 0; i < kKeys; ++i) cache.put(i, i * 10);
    std::vector<std::thread> pool;
    for (int t = 0; t < kThreads; ++t) {
        pool.emplace_back([&cache, t] {
            std::mt19937 rng(static_cast<unsigned>(t) + 1u);
            for (int i = 0; i < kIters; ++i) {
                int key = static_cast<int>(rng() % kKeys);
                switch (rng() % 3) {
                    case 0: cache.put(key, key + t); break;
                    case 1: (void)cache.get(key); break;
                    default: (void)cache.erase(key); break;
                }
            }
        });
    }
    for (auto& th : pool) th.join();
    assert(cache.size() <= cache.capacity());
    assert(cache.size() == cache.order().size());
    for (int k : cache.order()) {                 // value was written by some thread
        int v = *cache.get(k);
        assert(v >= k && v < k + kThreads);
    }
}

int main() {
    testEvictionOrder();
    testUpdateRefreshesRecency();
    testErase();
    testConcurrentAccess();
    bool threw = false;
    try { LRUCache<int, int> bad(0); } catch (const std::invalid_argument&) { threw = true; }
    assert(threw);
    std::printf("all LRU cache tests passed\n");
    return 0;
}
