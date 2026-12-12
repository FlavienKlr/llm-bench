// Thread-safe fixed-capacity LRU cache with unit tests.
// Build & run: g++ -std=c++17 -O2 -pthread lru_cache.cpp && ./a.out
// (add -fsanitize=thread to the build if you want a race-free check)
#include <atomic>
#include <cassert>
#include <cstddef>
#include <iostream>
#include <list>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// One mutex guards every operation, so an instance may be shared by threads.
// `order_` keeps the most recently used entry at the front and the least
// recently used entry at the back; the back is what eviction removes.
template <typename Key, typename Value>
class LruCache {
public:
    explicit LruCache(std::size_t capacity) : capacity_(capacity) {}

    // Insert or update `key` as most recently used, then evict least recently
    // used entries until the size fits. True if something was evicted.
    bool put(const Key& key, const Value& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (capacity_ == 0) return false;                 // zero capacity: no-op
        auto it = index_.find(key);
        if (it != index_.end()) {                         // update: no eviction
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return false;
        }
        order_.emplace_front(key, value);
        index_.emplace(key, order_.begin());
        bool evicted = false;
        while (index_.size() > capacity_) {
            index_.erase(order_.back().first);
            order_.pop_back();
            evicted = true;
        }
        return evicted;
    }

    // Copy the value stored for `key` into `out`; marks it most recently used.
    bool get(const Key& key, Value& out) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        out = it->second->second;
        order_.splice(order_.begin(), order_, it->second);
        return true;
    }

    bool erase(const Key& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        order_.erase(it->second);
        index_.erase(it);
        return true;
    }

    std::size_t size() const { std::lock_guard<std::mutex> l(mutex_); return index_.size(); }
    std::size_t capacity() const { return capacity_; }
    bool empty() const { return size() == 0; }
    void clear() { std::lock_guard<std::mutex> l(mutex_); order_.clear(); index_.clear(); }

    // Keys from most to least recently used (helper used by the tests).
    std::vector<Key> lruOrder() const {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<Key> keys;
        keys.reserve(order_.size());
        for (const auto& kv : order_) keys.push_back(kv.first);
        return keys;
    }

private:
    using List = std::list<std::pair<Key, Value>>;
    std::size_t capacity_;
    mutable std::mutex mutex_;
    List order_;                                   // front = MRU, back = LRU
    std::unordered_map<Key, typename List::iterator> index_;
};

template <typename Key, typename Value>
void expectOrder(const LruCache<Key, Value>& cache, const std::vector<Key>& want) {
    const std::vector<Key> got = cache.lruOrder();
    assert(got == want);
}

void testEvictionOrder() {
    LruCache<int, std::string> cache(3);
    std::string v;
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");
    expectOrder(cache, {3, 2, 1});
    assert(cache.get(1, v) && v == "one");         // 1 becomes MRU, 2 is LRU
    assert(cache.put(4, "four"));                  // evicts 2
    assert(cache.size() == 3);
    expectOrder(cache, {4, 1, 3});
    assert(!cache.get(2, v));
    assert(cache.get(1, v) && v == "one");
    assert(cache.get(3, v) && v == "three");
    assert(cache.get(4, v) && v == "four");
    expectOrder(cache, {4, 3, 1});
}

void testUpdateExistingKey() {
    LruCache<std::string, int> cache(2);
    int v = 0;
    cache.put("x", 1);
    cache.put("y", 2);
    assert(!cache.put("x", 11));                   // update: capacity untouched
    assert(cache.size() == 2);
    assert(cache.get("x", v) && v == 11);          // refreshes recency
    expectOrder(cache, {"x", "y"});
    cache.put("z", 3);                             // "y" is now the LRU entry
    assert(cache.size() == 2);
    assert(!cache.get("y", v));
    assert(cache.get("x", v) && v == 11);
    assert(cache.get("z", v) && v == 3);
}

void testErase() {
    LruCache<int, int> cache(4);
    int v = 0;
    for (int i = 0; i < 3; ++i) cache.put(i, i * i);
    expectOrder(cache, {2, 1, 0});
    assert(cache.erase(1));
    assert(!cache.erase(1));
    assert(cache.size() == 2);
    expectOrder(cache, {2, 0});
    assert(!cache.get(1, v));
    assert(cache.get(0, v) && v == 0);
    assert(cache.get(2, v) && v == 4);
    cache.put(3, 9);
    cache.put(4, 16);
    assert(cache.size() == 4);                     // erased slots are reusable
    assert(cache.erase(4));
    assert(!cache.empty());
    cache.clear();
    assert(cache.size() == 0 && cache.empty());
    assert(!cache.get(0, v) && !cache.get(2, v) && !cache.get(3, v));
}

void testZeroCapacity() {
    LruCache<int, int> cache(0);
    int v = 0;
    assert(!cache.put(1, 1) && cache.empty() && cache.capacity() == 0);
    assert(!cache.get(1, v) && !cache.erase(1) && cache.lruOrder().empty());
}

void testConcurrentAccess() {
    constexpr std::size_t kCapacity = 8;
    constexpr int kKeys = 64;
    constexpr int kSteps = 4000;
    LruCache<int, int> cache(kCapacity);
    for (int i = 0; i < kKeys; ++i) cache.put(i, i);
    std::atomic<long> hits{0}, evicted{0}, erased{0};
    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t) {
        threads.emplace_back([&cache, &hits, &evicted, &erased, t] {
            std::mt19937 rng(static_cast<unsigned>(t) * 7919u + 1u);
            int v = 0;
            for (int step = 0; step < kSteps; ++step) {
                const int key = static_cast<int>(rng() % static_cast<unsigned>(kKeys));
                const unsigned op = rng() % 3;
                if (op == 0) { if (cache.put(key, key * 2)) ++evicted; }
                else if (op == 1) { if (cache.get(key, v)) ++hits; }
                else if (cache.erase(key)) ++erased;
            }
        });
    }
    for (std::thread& th : threads) th.join();

    assert(cache.size() <= kCapacity && cache.capacity() == kCapacity);
    assert(hits.load() > 0 && evicted.load() > 0 && erased.load() > 0);
    std::cout << "concurrent: hits=" << hits.load() << " evictions=" << evicted.load()
              << " erasures=" << erased.load() << " size=" << cache.size() << '\n';

    // Still correct after the race: refill, read back, then evict in order.
    cache.clear();
    for (int i = 0; i < static_cast<int>(kCapacity); ++i) cache.put(i, i * 10);
    assert(cache.size() == kCapacity);
    int v = 0;
    for (int i = 0; i < static_cast<int>(kCapacity); ++i) assert(cache.get(i, v) && v == i * 10);
    assert(cache.put(static_cast<int>(kCapacity), 999));   // evicts key 0
    assert(cache.size() == kCapacity && !cache.get(0, v));
}

int main() {
    testEvictionOrder(); testUpdateExistingKey(); testErase();
    testZeroCapacity(); testConcurrentAccess();
    std::cout << "all tests passed\n";
    return 0;
}
