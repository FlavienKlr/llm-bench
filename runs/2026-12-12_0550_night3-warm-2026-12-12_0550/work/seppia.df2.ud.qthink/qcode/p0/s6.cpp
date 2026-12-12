// Thread-safe LRU cache (C++17) with unit tests.
// Container invariants: items_.front() == most recently used,
// items_.back() == least recently used (next candidate for eviction).
#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename K, typename V>
class LRUCache {
public:
    struct Stats {
        std::size_t hits = 0, misses = 0, updates = 0, evictions = 0;
    };

    explicit LRUCache(std::size_t capacity) : cap_(capacity) {}

    LRUCache(const LRUCache&) = delete;
    LRUCache& operator=(const LRUCache&) = delete;

    // Returns false if absent; on success copies the value and promotes the key.
    bool get(const K& key, V& out) {
        std::lock_guard<std::mutex> lk(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) { ++stats_.misses; return false; }
        items_.splice(items_.begin(), items_, it->second);
        out = it->second->second;
        ++stats_.hits;
        return true;
    }

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lk(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) { ++stats_.misses; return std::nullopt; }
        items_.splice(items_.begin(), items_, it->second);
        ++stats_.hits;
        return it->second->second;
    }

    // Inserts or updates; evicts the least recently used key if over capacity.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lk(mtx_);
        if (cap_ == 0) return;
        if (auto it = map_.find(key); it != map_.end()) {
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            ++stats_.updates;
            return;
        }
        items_.emplace_front(key, value);
        map_.emplace(key, items_.begin());
        if (items_.size() > cap_) {
            map_.erase(items_.back().first);
            items_.pop_back();
            ++stats_.evictions;
        }
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lk(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second);
        map_.erase(it);
        return true;
    }

    bool contains(const K& key) {
        std::lock_guard<std::mutex> lk(mtx_);
        return map_.find(key) != map_.end();
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lk(mtx_);
        return map_.size();
    }

    std::size_t capacity() const { return cap_; }

    Stats stats() const {
        std::lock_guard<std::mutex> lk(mtx_);
        return stats_;
    }

    // Snapshot ordered least-recently-used first.
    std::vector<K> keysLRUtoMRU() const {
        std::lock_guard<std::mutex> lk(mtx_);
        std::vector<K> out;
        out.reserve(items_.size());
        for (auto it = items_.rbegin(); it != items_.rend(); ++it) out.push_back(it->first);
        return out;
    }

private:
    using Item = std::pair<K, V>;
    using List = std::list<Item>;

    mutable std::mutex mtx_;
    List items_;                                    // front() = MRU, back() = LRU
    std::unordered_map<K, typename List::iterator> map_;
    std::size_t cap_;
    Stats stats_;
};

namespace {

void testEvictionOrder() {
    LRUCache<std::string, int> c(3);
    c.put("a", 1); c.put("b", 2); c.put("c", 3);
    int v = 0;
    assert(c.get("a", v) && v == 1);          // "a" promoted to MRU
    c.put("d", 4);                            // evicts "b" (LRU)
    assert(!c.contains("b") && c.size() == 3);
    assert(!c.get("b").has_value());
    const std::vector<std::string> expect = {"c", "a", "d"};
    assert(c.keysLRUtoMRU() == expect);
    const auto s = c.stats();
    assert(s.hits == 1 && s.misses == 1 && s.evictions == 1 && s.updates == 0);
}

void testUpdateExistingKey() {
    LRUCache<int, int> c(3);
    c.put(1, 10); c.put(2, 20); c.put(3, 30);
    c.put(1, 11);                             // update: no eviction, becomes MRU
    assert(c.size() == 3 && c.stats().evictions == 0 && c.stats().updates == 1);
    c.put(4, 40);                             // now 2 is LRU -> evicted
    assert(!c.contains(2));
    const std::vector<int> expect = {3, 1, 4};
    assert(c.keysLRUtoMRU() == expect);
    auto v = c.get(1);
    assert(v && *v == 11);
}

void testErase() {
    LRUCache<int, int> c(3);
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    assert(c.erase(2) && !c.erase(2));
    assert(c.size() == 2 && !c.contains(2));
    c.put(4, 4);                              // MRU-first: 4,3,1 (still at capacity)
    assert(c.size() == 3 && c.stats().evictions == 0);
    c.put(5, 5);                              // evicts 1 (LRU)
    assert(!c.contains(1) && c.contains(3));
    const std::vector<int> mid = {3, 4, 5};
    assert(c.keysLRUtoMRU() == mid);
    c.put(2, 22);                             // re-insert an erased key, evicts 3
    assert(!c.contains(3) && c.size() == 3);
    const std::vector<int> after = {4, 5, 2};
    assert(c.keysLRUtoMRU() == after);
    auto v = c.get(2);
    assert(v && *v == 22);
}

void testCapacityEdgeCases() {
    LRUCache<int, int> one(1);
    one.put(1, 1);
    one.put(2, 2);
    assert(one.size() == 1 && !one.contains(1) && one.contains(2));
    auto v = one.get(2);
    assert(v && *v == 2 && one.stats().evictions == 1);

    LRUCache<int, int> zero(0);
    zero.put(1, 1);
    assert(zero.size() == 0 && !zero.get(1).has_value() && !zero.erase(1));
    assert(zero.keysLRUtoMRU().empty());

    LRUCache<int, std::string> s(2);
    s.put(7, "hello");
    auto t = s.get(7);
    assert(t && *t == "hello");
}

void testConcurrentAccess() {
    constexpr std::size_t kCap = 256;
    constexpr int kIters = 2000;
    constexpr int kThreads = 4;
    constexpr int kKeysPerThread = 16;

    LRUCache<int, int> cache(kCap);
    std::atomic<long long> ops{0};
    std::vector<std::thread> pool;
    pool.reserve(kThreads);

    for (int id = 0; id < kThreads; ++id) {
        pool.emplace_back([&cache, &ops, id] {
            unsigned seed = 1234u + 7919u * static_cast<unsigned>(id);
            for (int i = 0; i < kIters; ++i) {
                seed = seed * 1664525u + 1013904223u;
                const int key = id * kKeysPerThread + static_cast<int>(seed >> 8) % kKeysPerThread;
                cache.put(key, key * 3);
                if (auto v = cache.get(key)) assert(*v == key * 3);
                if ((seed & 7u) == 0u) cache.erase(key);
                cache.get(-1 - id);                        // guaranteed miss
                assert(cache.size() <= kCap);
                ops.fetch_add(1, std::memory_order_relaxed);
            }
        });
    }
    for (auto& t : pool) t.join();

    assert(ops.load() == static_cast<long long>(kThreads) * kIters);
    assert(cache.size() <= kCap);
    assert(cache.keysLRUtoMRU().size() == cache.size());
    assert(cache.stats().hits + cache.stats().misses > 0);

    // After the race is over: every key holds exactly the value it was written with.
    const int total = kThreads * kKeysPerThread;
    for (int k = 0; k < total; ++k) cache.put(k, k * 3);
    assert(cache.size() == total);
    for (int k = 0; k < total; ++k) {
        auto v = cache.get(k);
        assert(v && *v == k * 3);
    }
}

}  // namespace

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testCapacityEdgeCases();
    testConcurrentAccess();
    return 0;
}
