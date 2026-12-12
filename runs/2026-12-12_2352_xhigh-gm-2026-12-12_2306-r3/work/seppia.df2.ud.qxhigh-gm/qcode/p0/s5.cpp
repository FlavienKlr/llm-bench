// lru_cache.cpp -- thread-safe LRU cache template + unit tests.
// Build: g++ -std=c++17 -pthread -O2 lru_cache.cpp -o lru_cache && ./lru_cache
#include <atomic>
#include <cassert>
#include <iostream>
#include <list>
#include <mutex>
#include <optional>
#include <random>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Fixed-capacity LRU cache. get/put/erase are all mutex-guarded, so any mix of
// them may be called concurrently from several threads. Both get() and put()
// mark the touched key as most-recently-used.
template <typename K, typename V>
class LruCache {
public:
    explicit LruCache(std::size_t capacity) : capacity_(capacity) {}
    LruCache(const LruCache&) = delete;
    LruCache& operator=(const LruCache&) = delete;

    // Returns a copy of the stored value, or nullopt when the key is absent.
    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        entries_.splice(entries_.begin(), entries_, it->second);  // refresh recency
        return it->second->second;
    }

    // Inserts or updates a key; evicts the least-recently-used entry when full.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mu_);
        if (capacity_ == 0) return;  // zero capacity is a valid no-op cache
        if (auto it = map_.find(key); it != map_.end()) {
            it->second->second = value;
            entries_.splice(entries_.begin(), entries_, it->second);
            return;
        }
        while (entries_.size() >= capacity_) {
            map_.erase(entries_.back().first);
            entries_.pop_back();
        }
        entries_.emplace_front(key, value);
        map_.emplace(key, entries_.begin());
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        entries_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mu_);
        return entries_.size();
    }

    std::vector<K> keysMRUToLRU() const {
        std::lock_guard<std::mutex> lock(mu_);
        std::vector<K> out;
        out.reserve(entries_.size());
        for (const auto& e : entries_) out.push_back(e.first);
        return out;
    }

    void clear() {
        std::lock_guard<std::mutex> lock(mu_);
        entries_.clear();
        map_.clear();
    }

    // Debug helper used by the tests: verifies the two containers stay in sync.
    bool checkInvariants() const {
        std::lock_guard<std::mutex> lock(mu_);
        if (entries_.size() != map_.size() || entries_.size() > capacity_) return false;
        for (const auto& e : entries_) {
            auto it = map_.find(e.first);
            if (it == map_.end() || it->second->first != e.first) return false;
        }
        return true;
    }

private:
    mutable std::mutex mu_;
    const std::size_t capacity_;
    std::list<std::pair<K, V>> entries_;  // front() == most recently used
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // 1) Eviction order: a get() refreshes recency, so the next full put()
    //    drops the oldest key.
    {
        LruCache<int, int> c(3);
        c.put(1, 10); c.put(2, 20); c.put(3, 30);
        assert(c.size() == 3);
        assert(!c.get(99).has_value());
        assert(c.get(1).value() == 10);                       // 1 -> MRU, 2 -> LRU
        assert((c.keysMRUToLRU() == std::vector<int>{1, 3, 2}));
        c.put(4, 40);                                         // evicts key 2
        assert(!c.get(2).has_value());
        assert((c.keysMRUToLRU() == std::vector<int>{4, 1, 3}));
        c.put(5, 50);                                         // evicts key 3
        assert(!c.get(3).has_value());
        assert(c.get(1).value() == 10 && c.get(4).value() == 40 && c.get(5).value() == 50);
        assert(c.size() == 3 && c.checkInvariants());
    }

    // 2) Updating an existing key replaces the value, does not grow the cache
    //    and makes that key the most recently used.
    {
        LruCache<std::string, int> c(2);
        c.put("a", 1); c.put("b", 2);
        c.put("a", 11);
        assert(c.size() == 2);
        assert(c.get("a").value() == 11);
        assert((c.keysMRUToLRU() == std::vector<std::string>{"a", "b"}));
        c.put("b", 22);
        assert(c.size() == 2 && c.get("b").value() == 22);
        assert((c.keysMRUToLRU() == std::vector<std::string>{"b", "a"}));
        c.put("c", 3);                                        // now evicts "a"
        assert(!c.get("a").has_value());
        assert(c.get("b").value() == 22 && c.get("c").value() == 3);
        assert(c.checkInvariants());
    }

    // 3) erase removes a key, keeps the relative order, reports misses.
    {
        LruCache<int, int> c(3);
        c.put(1, 1); c.put(2, 2); c.put(3, 3);
        assert(c.erase(2));
        assert(c.size() == 2 && !c.get(2).has_value());
        assert(!c.erase(2) && !c.erase(99));
        assert((c.keysMRUToLRU() == std::vector<int>{3, 1}));
        assert(c.erase(3));
        assert((c.keysMRUToLRU() == std::vector<int>{1}));
        c.put(4, 4); c.put(5, 5); c.put(6, 6);                // 1 becomes LRU and is evicted
        assert(!c.get(1).has_value());
        assert((c.keysMRUToLRU() == std::vector<int>{6, 5, 4}));
        c.clear();
        assert(c.size() == 0 && !c.get(4).has_value() && c.checkInvariants());
    }

    // 4) Boundary capacities.
    {
        LruCache<int, int> one(1);
        one.put(1, 1); one.put(2, 2);
        assert(one.size() == 1 && one.get(2).value() == 2 && !one.get(1).has_value());
        LruCache<int, int> zero(0);
        zero.put(1, 1);
        assert(zero.size() == 0 && !zero.get(1).has_value() && zero.checkInvariants());
    }

    // 5) Concurrent access from 4 threads: no deadlock, no corruption, and the
    //    capacity invariant holds while the mutex is heavily contended.
    {
        const std::size_t capacity = 40;
        const int nThreads = 4, opsPerThread = 20000;
        LruCache<int, long long> cache(capacity);
        std::atomic<long long> ops{0};
        std::vector<std::thread> pool;
        pool.reserve(nThreads);
        for (int t = 0; t < nThreads; ++t) {
            pool.emplace_back([&cache, &ops, capacity, t, opsPerThread] {
                std::mt19937 rng(0x9E3779B9u + static_cast<unsigned>(t));
                for (int i = 0; i < opsPerThread; ++i) {
                    const int key = static_cast<int>(rng() % (capacity * 3));
                    switch (rng() % 3) {
                        case 0: cache.put(key, key * 1000LL + t); break;
                        case 1: cache.get(key); break;
                        default: cache.erase(key); break;
                    }
                    ops.fetch_add(1, std::memory_order_relaxed);
                    assert(cache.size() <= capacity);
                }
            });
        }
        for (auto& th : pool) th.join();
        assert(ops.load() == static_cast<long long>(nThreads) * opsPerThread);
        assert(cache.size() <= capacity && cache.checkInvariants());

        // Deterministic post-check: exact LRU behaviour survives the race.
        cache.clear();
        for (int k = 0; k < 100; ++k) cache.put(k, k);
        assert(cache.size() == capacity);
        const int firstKept = 100 - static_cast<int>(capacity);
        for (int k = firstKept; k < 100; ++k) assert(cache.get(k).value() == k);
        assert(!cache.get(firstKept - 1).has_value());
        std::cout << "all tests passed (" << ops.load() << " concurrent ops)\n";
    }
    return 0;
}
