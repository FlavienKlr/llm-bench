// Thread-safe LRU cache (C++17) with unit tests.
// Build: g++ -std=c++17 -pthread -O2 lru_cache.cpp
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdio>
#include <initializer_list>
#include <iterator>
#include <list>
#include <mutex>
#include <shared_mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename Key, typename Value>
class LruCache {
public:
    explicit LruCache(std::size_t capacity = 16) : capacity_(capacity) {}

    // Returns false when the key is absent; otherwise fills `out` and refreshes recency.
    bool get(const Key& key, Value& out) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        order_.splice(order_.begin(), order_, it->second);  // move to MRU position
        out = it->second->second;
        return true;
    }

    // Inserts or updates a key, evicting least-recently-used entries as needed.
    void put(const Key& key, Value value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it != index_.end()) {
            it->second->second = std::move(value);
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (capacity_ == 0) return;
        while (order_.size() >= capacity_) evict_lru();
        order_.emplace_front(key, std::move(value));
        index_.emplace(key, order_.begin());
    }

    bool erase(const Key& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        order_.erase(it->second);
        index_.erase(it);
        return true;
    }

    bool contains(const Key& key) const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return index_.find(key) != index_.end();
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return index_.size();
    }

    // Snapshot of the keys, most-recently-used first (test/debug helper).
    std::vector<Key> keys_mru_first() const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        std::vector<Key> keys;
        keys.reserve(order_.size());
        for (const auto& kv : order_) keys.push_back(kv.first);
        return keys;
    }

private:
    void evict_lru() {  // requires !order_.empty()
        auto lru = std::prev(order_.end());
        index_.erase(lru->first);
        order_.erase(lru);
    }

    using Nodes = std::list<std::pair<Key, Value>>;
    Nodes order_;  // front == most recently used, back == least recently used
    std::unordered_map<Key, typename Nodes::iterator> index_;
    std::size_t capacity_;
    mutable std::shared_mutex mutex_;
};

template <typename Key>
bool mru_is(const std::vector<Key>& actual, std::initializer_list<Key> expected) {
    return actual.size() == expected.size() &&
           std::equal(actual.begin(), actual.end(), expected.begin());
}

static void test_eviction_order() {
    LruCache<int, std::string> cache(3);
    std::string value;
    cache.put(1, "one"); cache.put(2, "two"); cache.put(3, "three");
    assert(cache.size() == 3);
    assert(mru_is(cache.keys_mru_first(), {3, 2, 1}));
    assert(cache.get(1, value) && value == "one");              // 1 becomes MRU
    assert(mru_is(cache.keys_mru_first(), {1, 3, 2}));
    cache.put(4, "four");                                       // evicts LRU key 2
    assert(!cache.contains(2) && cache.size() == 3);
    assert(mru_is(cache.keys_mru_first(), {4, 1, 3}));
    cache.put(5, "five");                                       // evicts LRU key 3
    assert(!cache.contains(3));
    assert(cache.get(1, value) && value == "one");
    assert(cache.get(4, value) && value == "four");
    assert(!cache.get(9, value));                               // miss: no reordering
    assert(mru_is(cache.keys_mru_first(), {5, 4, 1}));
}

static void test_update_existing_key() {
    LruCache<std::string, int> cache(2);
    int value = 0;
    cache.put("a", 1);
    cache.put("b", 2);
    cache.put("a", 42);                                         // in-place update
    assert(cache.size() == 2);
    assert(mru_is(cache.keys_mru_first(), {"a", "b"}));
    assert(cache.get("a", value) && value == 42);
    cache.put("c", 3);                                          // "b" is now LRU
    assert(!cache.contains("b") && cache.size() == 2);
    assert(cache.get("c", value) && value == 3);
    assert(mru_is(cache.keys_mru_first(), {"c", "a"}));
    assert(!cache.get("zzz", value));
}

static void test_erase_and_zero_capacity() {
    LruCache<int, int> cache(3);
    int value = 0;
    for (int i = 1; i <= 3; ++i) cache.put(i, i * 10);
    assert(cache.erase(2) && !cache.erase(2));
    assert(cache.size() == 2 && !cache.contains(2));
    assert(mru_is(cache.keys_mru_first(), {3, 1}));
    cache.put(4, 40);                                           // room left: no eviction
    assert(cache.size() == 3 && cache.get(4, value) && value == 40);
    cache.put(5, 50);                                           // evicts LRU key 1
    assert(!cache.contains(1) && cache.contains(3));
    assert(cache.erase(cache.keys_mru_first().front()) && cache.size() == 2);

    LruCache<int, int> none(0);                                 // zero capacity stores nothing
    none.put(7, 7);
    assert(none.size() == 0 && none.keys_mru_first().empty());
    assert(!none.get(7, value) && !none.erase(7));
}

static void test_concurrent_access() {
    constexpr std::size_t kCapacity = 100;
    constexpr int kPerThread = 2000;
    LruCache<int, int> cache(kCapacity);
    const auto value_for = [](int k) { return k * 7; };

    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t) {
        threads.emplace_back([&cache, &value_for, t] {
            for (int i = 0; i < kPerThread; ++i) {
                const int own = t * kPerThread + i;   // thread-private key
                const int shared = i % 64;            // contended key range
                cache.put(own, value_for(own));
                cache.put(shared, value_for(shared));
                assert(cache.size() <= kCapacity);
                int value = 0;
                if (cache.get(own, value)) assert(value == value_for(own));
                if (cache.get(shared, value)) assert(value == value_for(shared));
                if (i % 512 == 0) { cache.erase(own); cache.erase(shared); }
            }
        });
    }
    for (auto& th : threads) th.join();

    assert(cache.size() == kCapacity);                 // bounded and fully populated
    for (int key : cache.keys_mru_first()) {
        int value = -1;
        assert(cache.get(key, value) && value == value_for(key));
    }
    assert(cache.size() == kCapacity);
}

int main() {
    test_eviction_order();
    test_update_existing_key();
    test_erase_and_zero_capacity();
    test_concurrent_access();
    std::printf("All LRU cache tests passed.\n");
    return 0;
}
