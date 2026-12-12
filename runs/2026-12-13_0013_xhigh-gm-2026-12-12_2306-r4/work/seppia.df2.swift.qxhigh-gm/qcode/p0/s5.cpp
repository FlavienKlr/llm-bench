// Thread-safe LRU cache, C++17.  Build: g++ -std=c++17 -O2 -pthread lru.cpp && ./a.out
#include <cassert>
#include <cstddef>
#include <cstdio>
#include <iterator>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Fixed-capacity LRU cache: get/put/erase are mutually exclusive, and inserting
// past capacity evicts the least recently used entry.  front of list_ == MRU.
template <typename K, typename V>
class LruCache {
  public:
    explicit LruCache(std::size_t capacity) : cap_(capacity) {}

    void put(const K& key, const V& value) {  // insert or update (refreshes recency)
        std::unique_lock<std::shared_mutex> lk(mtx_);
        auto it = map_.find(key);
        if (it != map_.end()) order_.erase(it->second);
        order_.push_front(std::make_pair(key, value));
        map_[key] = order_.begin();
        while (order_.size() > cap_) {        // evict LRU (also handles capacity 0)
            map_.erase(std::prev(order_.end())->first);
            order_.pop_back();
        }
    }

    std::optional<V> get(const K& key) {      // promotes key to MRU
        std::unique_lock<std::shared_mutex> lk(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second);
        return it->second->second;
    }

    bool erase(const K& key) {                // true if the key was present
        std::unique_lock<std::shared_mutex> lk(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second);
        map_.erase(it);
        return true;
    }

    bool contains(const K& key) const {       // non-mutating, shared lock
        std::shared_lock<std::shared_mutex> lk(mtx_);
        return map_.find(key) != map_.end();
    }

    std::vector<K> mruToLru() const {         // introspection for tests
        std::shared_lock<std::shared_mutex> lk(mtx_);
        std::vector<K> out;
        out.reserve(order_.size());
        for (const auto& kv : order_) out.push_back(kv.first);
        return out;
    }
    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lk(mtx_);
        return order_.size();
    }
    std::size_t capacity() const { return cap_; }

  private:
    std::size_t cap_;
    mutable std::shared_mutex mtx_;
    std::list<std::pair<K, V>> order_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

static void testEvictionOrder() {
    LruCache<int, int> c(3);
    c.put(1, 10); c.put(2, 20); c.put(3, 30);
    assert(c.size() == 3 && c.capacity() == 3);
    assert(c.get(1).value() == 10);                  // 1 becomes MRU
    c.put(4, 40);                                    // evicts 2 (the LRU)
    assert(!c.contains(2) && c.contains(1) && c.contains(3) && c.contains(4));
    assert(c.size() == 3);
    assert((c.mruToLru() == std::vector<int>{4, 3, 1}));
    assert(c.get(2) == std::nullopt);
    c.put(5, 50);                                    // evicts 3
    assert(!c.contains(3) && c.contains(1) && c.contains(4) && c.contains(5));
    std::puts("eviction order ok");
}

static void testUpdateAndErase() {
    LruCache<std::string, int> c(2);
    c.put("a", 1); c.put("b", 2);
    c.put("a", 11);                                  // update: size stays 2, "a" -> MRU
    assert(c.size() == 2 && c.get("a").value() == 11);
    assert((c.mruToLru() == std::vector<std::string>{"a", "b"}));
    c.put("c", 3);                                   // "b" is LRU -> evicted
    assert(!c.contains("b") && c.size() == 2);
    assert(c.erase("a") && !c.erase("a"));           // erase reports presence
    assert(c.size() == 1 && !c.contains("a"));
    c.put("a", 100);                                 // evicted key re-insertable
    assert(c.size() == 2 && c.get("a").value() == 100);
    std::puts("update/erase ok");
}

static void testSmallCapacities() {
    LruCache<int, int> one(1);
    one.put(1, 1); one.put(2, 2);
    assert(one.size() == 1 && !one.contains(1) && one.get(2).value() == 2);
    LruCache<int, int> zero(0);
    zero.put(1, 1);
    assert(zero.size() == 0 && !zero.contains(1) && zero.get(1) == std::nullopt);
    std::puts("tiny capacities ok");
}

// 4 threads on disjoint key ranges, capacity large enough: every non-erased key survives.
static void testConcurrentDisjointKeys() {
    const int kT = 4, kN = 500;
    LruCache<int, int> c(kT * kN + 1);
    std::vector<std::thread> th;
    for (int t = 0; t < kT; ++t)
        th.emplace_back([&c, t, kN] {
            for (int i = 0; i < kN; ++i) {
                c.put(t * kN + i, i);
                assert(c.get(t * kN + i).value() == i);
                if (i % 10 == 0) assert(c.erase(t * kN + i));
            }
        });
    for (auto& x : th) x.join();
    const std::size_t per = kN - kN / 10;            // i = 0,10,...,490 were erased
    assert(c.size() == kT * per);
    for (int t = 0; t < kT; ++t) {
        assert(!c.contains(t * kN) && c.contains(t * kN + 1));
        assert(c.get(t * kN + 3).value() == 3);
    }
    std::puts("concurrent disjoint keys ok");
}

// 4 threads hammering one small shared cache: eviction + internal consistency.
static void testConcurrentSharedKeys() {
    LruCache<int, int> c(8);
    std::vector<std::thread> th;
    for (int t = 0; t < 4; ++t)
        th.emplace_back([&c, t] {
            for (int i = 0; i < 20000; ++i) {
                int k = (t * 7 + i) % 32;
                c.put(k, t);
                (void)c.get(k);
                if (i % 5 == 0) (void)c.erase(k);
                assert(c.size() <= c.capacity());
            }
        });
    for (auto& x : th) x.join();
    assert(c.size() > 0 && c.size() <= 8);
    assert(c.mruToLru().size() == c.size());
    std::puts("concurrent shared keys ok");
}

int main() {
    testEvictionOrder();
    testUpdateAndErase();
    testSmallCapacities();
    testConcurrentDisjointKeys();
    testConcurrentSharedKeys();
    std::puts("all LRU cache tests passed");
    return 0;
}
