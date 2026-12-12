#include <algorithm>
#include <atomic>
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

// Thread-safe LRU cache: O(1) get/put/erase using a hash map plus a doubly
// linked list holding entries in MRU -> LRU order.
template <typename K, typename V>
class LruCache {
  public:
    explicit LruCache(std::size_t capacity) : capacity_(capacity) {
        if (capacity_ == 0) throw std::invalid_argument("LruCache: capacity must be > 0");
    }
    LruCache(const LruCache&) = delete;
    LruCache& operator=(const LruCache&) = delete;

    // Returns the value and marks the entry most-recently-used, or nullopt.
    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = index_.find(key);
        if (it == index_.end()) return std::nullopt;
        entries_.splice(entries_.begin(), entries_, it->second);  // promote to MRU
        return it->second->second;
    }

    // Inserts or updates; evicts the least-recently-used entry if over capacity.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = index_.find(key);
        if (it != index_.end()) {  // in-place update: no eviction needed
            it->second->second = value;
            entries_.splice(entries_.begin(), entries_, it->second);
            return;
        }
        entries_.emplace_front(key, value);
        index_.emplace(key, entries_.begin());
        while (entries_.size() > capacity_) evictOldest();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        entries_.erase(it->second);
        index_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mtx_);
        return index_.size();
    }
    std::size_t capacity() const { return capacity_; }
    std::vector<K> keysMruToLru() const {
        std::lock_guard<std::mutex> lock(mtx_);
        std::vector<K> out;
        out.reserve(entries_.size());
        for (const auto& e : entries_) out.push_back(e.first);
        return out;
    }

  private:
    void evictOldest() {  // caller holds the lock
        index_.erase(entries_.back().first);
        entries_.pop_back();
    }
    using Entry = std::pair<K, V>;
    std::size_t capacity_;
    mutable std::mutex mtx_;
    std::list<Entry> entries_;  // front == most recently used
    std::unordered_map<K, typename std::list<Entry>::iterator> index_;
};

static void testEvictionOrder() {
    LruCache<int, int> c(3);
    c.put(1, 10); c.put(2, 20); c.put(3, 30);
    assert(c.size() == 3);
    c.get(1);              // order becomes 1,3,2
    c.put(4, 40);          // evicts 2
    assert(c.keysMruToLru() == std::vector<int>{4, 1, 3});
    assert(!c.get(2).has_value());
    assert(c.get(1) == 10 && c.get(3) == 30 && c.get(4) == 40);
    LruCache<int, int> one(1);
    one.put(7, 7); one.put(8, 8);
    assert(!one.get(7).has_value() && one.get(8) == 8 && one.size() == 1);
}

static void testUpdateExistingKey() {
    LruCache<std::string, int> c(2);
    c.put("a", 1); c.put("b", 2);
    c.put("a", 11);  // update: refreshes recency, does not grow
    assert(c.size() == 2);
    assert(c.get("a") == 11);
    c.put("c", 3);   // "b" is now the LRU entry
    assert(!c.get("b").has_value());
    assert(c.get("a") == 11 && c.get("c") == 3 && c.size() == 2);
}

static void testErase() {
    LruCache<int, int> c(3);
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    assert(c.erase(2) && !c.erase(2));
    assert(c.size() == 2 && !c.get(2).has_value());
    assert(c.keysMruToLru() == std::vector<int>{3, 1});
    c.put(4, 4); c.put(5, 5);  // one overwrite forces eviction of 1
    assert(!c.get(1).has_value());
    assert(c.size() == 3 && c.get(5) == 5);
}

static void testConcurrentMixed() {
    constexpr int kCap = 100, kKeys = 400, kIters = 20000;
    LruCache<int, int> cache(kCap);
    for (int i = 0; i < kKeys; ++i) cache.put(i, i);
    assert(cache.size() == kCap);

    std::atomic<long long> ops{0};
    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t)
        threads.emplace_back([&cache, &ops, t] {
            unsigned s = 12345u + 1000u * static_cast<unsigned>(t);
            for (int i = 0; i < kIters; ++i) {
                s = s * 1664525u + 1013904223u;
                int key = static_cast<int>(s % static_cast<unsigned>(kKeys));
                switch (i % 3) {
                    case 0: cache.put(key, key * 2); break;
                    case 1: (void)cache.get(key); break;
                    default: (void)cache.erase(key); break;
                }
                ops.fetch_add(1, std::memory_order_relaxed);
            }
        });
    for (auto& th : threads) th.join();

    assert(ops.load() == 4LL * kIters);
    assert(cache.size() >= 0 && cache.size() <= cache.capacity());
    cache.put(42, 84);                    // still coherent afterwards
    assert(cache.get(42) == 84);
}

static void testConcurrentInsertNoLoss() {
    LruCache<int, int> c(1000);
    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t)
        threads.emplace_back([&c, t] {
            for (int i = 0; i < 250; ++i) c.put(t * 1000 + i, i);
        });
    for (auto& th : threads) threads_at_join(th);
    assert(c.size() == 1000);
    for (int t = 0; t < 4; ++t)
        for (int i = 0; i < 250; ++i) assert(c.get(t * 1000 + i).value_or(-1) == i);
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrentMixed();
    testConcurrentInsertNoLoss();
    std::cout << "all LruCache tests passed\n";
    return 0;
}
