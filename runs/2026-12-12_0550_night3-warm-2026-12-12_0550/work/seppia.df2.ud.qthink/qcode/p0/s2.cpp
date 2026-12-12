// Thread-safe LRU cache (C++17) with self-checking unit tests.
// Build: g++ -std=c++17 -pthread -O2 lru.cpp && ./a.out
#include <cassert>
#include <cstddef>
#include <iostream>
#include <list>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// ----------------------------------------------------------------- LruCache --
template <typename Key, typename Value>
class LruCache {
  public:
    using Entry = std::pair<Key, Value>;
    using Map = std::unordered_map<Key, typename std::list<Entry>::iterator>;

    explicit LruCache(std::size_t capacity) : capacity_(capacity) {}

    // Looks up key and marks it most-recently-used; nullopt if absent.
    std::optional<Value> get(const Key& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        entries_.splice(entries_.begin(), entries_, it->second);
        return it->second->second;
    }

    // Inserts or updates key; evicts the least-recently-used entry if full.
    void put(const Key& key, Value value) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (capacity_ == 0) return;
        if (auto it = map_.find(key); it != map_.end()) {
            it->second->second = std::move(value);
            entries_.splice(entries_.begin(), entries_, it->second);
            return;
        }
        if (entries_.size() >= capacity_) {  // full: drop LRU (list back)
            map_.erase(entries_.back().first);
            entries_.pop_back();
        }
        entries_.emplace_front(key, std::move(value));
        map_.emplace(key, entries_.begin());
    }

    bool erase(const Key& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        entries_.erase(it->second);
        map_.erase(it);
        return true;
    }

    void clear() {
        std::lock_guard<std::mutex> lock(mutex_);
        entries_.clear();
        map_.clear();
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.size();
    }
    std::size_t capacity() const noexcept { return capacity_; }

  private:
    std::size_t        capacity_;
    mutable std::mutex mutex_;
    std::list<Entry>   entries_;  // front == MRU, back == LRU
    Map                map_;
};

// ------------------------------------------------------------------- tests ---
static void testEvictionOrder() {
    LruCache<int, int> c(3);
    c.put(1, 100); c.put(2, 200); c.put(3, 300);
    assert(c.size() == 3);
    c.get(1);                  // 1 becomes MRU, so 2 is now the LRU victim
    c.put(4, 400);             // evicts 2
    assert(!c.get(2).has_value());
    assert(c.get(1) == 100 && c.get(3) == 300 && c.get(4) == 400);
    assert(c.size() == 3);
    c.get(3); c.get(4);        // 1 is now the LRU victim
    c.put(5, 500);
    assert(!c.get(1).has_value());
    assert(c.get(5) == 500 && c.size() == 3);
    std::cout << "eviction order OK\n";
}

static void testUpdateExistingKey() {
    LruCache<std::string, int> c(2);
    c.put("a", 1);
    c.put("b", 2);
    c.put("a", 11);            // update in place: no eviction, "a" becomes MRU
    assert(c.size() == 2);
    assert(c.get("a") == 11);
    c.put("c", 3);             // evicts "b"
    assert(!c.get("b").has_value());
    assert(c.get("a") == 11 && c.get("c") == 3);
    assert(c.size() == 2);
    std::cout << "update OK\n";
}

static void testErase() {
    LruCache<int, int> c(2);
    c.put(1, 1); c.put(2, 2);
    assert(c.erase(1));
    assert(c.size() == 1 && !c.get(1).has_value());
    assert(!c.erase(1) && !c.erase(99));   // idempotent misses
    c.put(3, 3);                           // full: {2, 3}
    c.put(4, 4);                           // evicts 2
    assert(!c.get(2).has_value() && c.get(3) == 3 && c.get(4) == 4);
    c.clear();
    assert(c.size() == 0 && !c.get(3).has_value());
    std::cout << "erase OK\n";
}

static void testDegenerateCapacities() {
    LruCache<int, int> zero(0);
    zero.put(1, 1);
    assert(zero.size() == 0 && !zero.get(1).has_value() && !zero.erase(1));
    LruCache<int, int> one(1);
    one.put(1, 1); one.put(2, 2);
    assert(one.size() == 1 && one.get(2) == 2 && !one.get(1).has_value());
    one.put(2, 22);
    assert(one.size() == 1 && one.get(2) == 22);
    std::cout << "degenerate capacities OK\n";
}

static void testConcurrentAccess() {
    constexpr std::size_t kCap = 64, kPer = 500;
    constexpr int kIters = 2000;
    LruCache<int, int> cache(kCap);
    std::vector<std::thread> workers;
    workers.reserve(4);
    for (int t = 0; t < 4; ++t) {
        workers.emplace_back([&cache, t, kPer, kIters] {
            for (int i = 0; i < kIters; ++i) {
                const int key = t * kPer + i % kPer;   // disjoint per thread
                cache.put(key, i);
                (void)cache.get(key);
                (void)cache.get(t * kPer + (kPer - 1)); // contended key
                if (i % 7 == 0) (void)cache.erase(key);
                assert(cache.size() <= cache.capacity());
            }
        });
    }
    for (auto& w : workers) w.join();
    assert(cache.size() <= kCap);
    cache.put(-1, 77);                  // still fully usable afterwards
    assert(cache.get(-1) == 77);
    for (int k = 0; k < 4 * kPer; ++k)  // no corruption / no cross-talk
        if (auto v = cache.get(k))
            assert(*v >= 0 && *v < kIters && *v % kPer == k % kPer);
    std::cout << "concurrent access OK (size=" << cache.size() << ")\n";
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testDegenerateCapacities();
    testConcurrentAccess();
    std::cout << "All LRU cache tests passed.\n";
    return 0;
}
