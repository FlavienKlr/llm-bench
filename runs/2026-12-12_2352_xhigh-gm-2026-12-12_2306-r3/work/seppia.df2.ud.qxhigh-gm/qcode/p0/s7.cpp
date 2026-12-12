// Thread-safe fixed-capacity LRU cache.
// Build & run: g++ -std=c++17 -O2 -pthread lru_cache.cpp && ./a.out
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstddef>
#include <list>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Every public method takes the same mutex, so one instance may be shared by
// many threads. Keys/values must be copyable and Hashable/EqComparable.
template <typename Key, typename Value>
class LRUCache {
public:
    using List = std::list<std::pair<Key, Value>>;  // front() == most recently used
    using Iter = typename List::iterator;

    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    LRUCache(const LRUCache&) = delete;
    LRUCache& operator=(const LRUCache&) = delete;

    // Hit: refreshes recency and stores the value in *out (if out != nullptr).
    bool get(const Key& key, Value* out) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) { ++misses_; return false; }
        items_.splice(items_.begin(), items_, it->second);  // iterators stay valid
        if (out != nullptr) *out = it->second->second;
        ++hits_;
        return true;
    }

    // Inserts or updates a key; evicts the least recently used entry when full.
    void put(const Key& key, const Value& value) {
        std::lock_guard<std::mutex> lock(mu_);
        if (auto it = index_.find(key); it != index_.end()) {  // existing key: update
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        if (capacity_ == 0) return;
        if (items_.size() >= capacity_) {
            index_.erase(items_.back().first);
            items_.pop_back();
            ++evictions_;
        }
        items_.emplace_front(key, value);
        index_.emplace(key, items_.begin());
    }

    // Removes a key; returns true if it was present.
    bool erase(const Key& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        items_.erase(it->second);
        index_.erase(it);
        return true;
    }

    void clear() {
        std::lock_guard<std::mutex> lock(mu_);
        items_.clear();
        index_.clear();
    }

    std::size_t size() const { std::lock_guard<std::mutex> l(mu_); return items_.size(); }
    std::size_t capacity() const { return capacity_; }
    std::size_t hits() const { std::lock_guard<std::mutex> l(mu_); return hits_; }
    std::size_t misses() const { std::lock_guard<std::mutex> l(mu_); return misses_; }
    std::size_t evictions() const { std::lock_guard<std::mutex> l(mu_); return evictions_; }

    // Keys ordered least- then most-recently used (for tests / diagnostics).
    std::vector<Key> keys_lru_first() const {
        std::lock_guard<std::mutex> lock(mu_);
        std::vector<Key> keys;
        keys.reserve(items_.size());
        for (const auto& kv : items_) keys.push_back(kv.first);
        std::reverse(keys.begin(), keys.end());
        return keys;
    }

private:
    mutable std::mutex mu_;
    const std::size_t capacity_;
    List items_;
    std::unordered_map<Key, Iter> index_;
    std::size_t hits_ = 0, misses_ = 0, evictions_ = 0;
};

static void test_eviction_order() {
    LRUCache<int, int> c(3);
    int v = 0;
    c.put(1, 10); c.put(2, 20); c.put(3, 30);
    assert(c.size() == 3 && c.evictions() == 0);
    assert(c.get(1, &v) && v == 10);                        // 1 becomes MRU
    assert((c.keys_lru_first() == std::vector<int>{2, 3, 1}));
    c.put(4, 40);                                           // evicts LRU key 2
    assert(c.size() == 3 && c.evictions() == 1);
    assert(!c.get(2, &v) && c.get(4, &v) && v == 40);
    assert((c.keys_lru_first() == std::vector<int>{3, 1, 4}));
}

static void test_update_existing_key() {
    LRUCache<std::string, int> c(2);
    int v = 0;
    c.put("a", 1); c.put("b", 2);
    c.put("a", 11);                                         // update: no eviction
    assert(c.size() == 2 && c.evictions() == 0);
    assert(c.get("a", &v) && v == 11);
    assert((c.keys_lru_first() == std::vector<std::string>{"b", "a"}));
    c.put("c", 3);                                          // "b" is now the victim
    assert(!c.get("b", &v) && c.get("c", &v) && c.get("a", &v));
    assert(c.size() == 2);
}

static void test_erase() {
    LRUCache<int, int> c(3);
    int v = 0;
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    assert(!c.erase(99));                                   // absent key
    assert(c.erase(2) && c.size() == 2);
    assert(!c.get(2, &v) && c.get(1, &v) && c.get(3, &v));
    c.put(4, 4); c.put(5, 5);                               // evicts key 1 only
    assert(c.size() == 3 && c.evictions() == 1 && !c.get(2, &v));
    assert((c.keys_lru_first() == std::vector<int>{3, 4, 5}));
    c.clear();
    assert(c.size() == 0 && c.capacity() == 3 && !c.get(5, &v));
}

static void test_zero_capacity() {
    LRUCache<int, int> c(0);
    int v = 0;
    c.put(1, 1);
    assert(c.size() == 0 && !c.get(1, &v) && c.keys_lru_first().empty());
}

static void test_concurrent_access() {
    constexpr std::size_t kCap = 200;
    constexpr int kShared = 900000;                         // keys all threads touch
    LRUCache<int, int> cache(kCap);
    std::vector<std::thread> threads;
    threads.reserve(4);
    for (int t = 0; t < 4; ++t) {
        threads.emplace_back([&cache, t] {
            for (int i = 0; i < 2000; ++i) {
                const int key = t * 100000 + i;
                cache.put(key, key * 7);
                int v = 0;
                if (cache.get(key, &v)) assert(v == key * 7);  // hit => correct value
                cache.erase(key);                              // may be gone: no crash
                for (int s = 0; s < 8; ++s) {                  // contended shared keys
                    cache.put(kShared + s, t);
                    if (cache.get(kShared + s, &v)) assert(v == t);
                }
                assert(!cache.get(-1, &v));                    // never inserted: miss
            }
        });
    }
    for (auto& th : threads) th.join();
    assert(cache.size() <= kCap);
    assert(cache.misses() >= 4 * 2000);            // the guaranteed misses were counted
    for (int i = 0; i < static_cast<int>(kCap); ++i) cache.put(5000000 + i, i);
    assert(cache.size() == kCap);                  // refilled exactly to capacity
    assert(cache.keys_lru_first().back() == 5000000 + kCap - 1);
}

int main() {
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_zero_capacity();
    test_concurrent_access();
    std::puts("all LRU cache tests passed");
    return 0;
}
