// Thread-safe LRU cache (C++17): one mutex guards the list + the index.
#include <algorithm>
#include <atomic>
#include <cassert>
#include <cstddef>
#include <iostream>
#include <list>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename K, typename V>
class LruCache {
public:
    using List = std::list<std::pair<K, V>>;
    using Map = std::unordered_map<K, typename List::iterator>;

    explicit LruCache(std::size_t capacity) : capacity_(capacity) {}

    // Returns false if the key is missing; on hit, refreshes recency.
    bool get(const K& key, V& out) {
        std::lock_guard<std::mutex> lk(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.splice(list_.begin(), list_, it->second);  // O(1) move to front
        out = it->second->second;
        return true;
    }
    // Inserts or updates a key, evicting the LRU entry when the cache is full.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lk(mutex_);
        if (capacity_ == 0) return;   // zero capacity stores nothing
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        if (list_.size() >= capacity_) {
            map_.erase(list_.back().first);
            list_.pop_back();
        }
        list_.emplace_front(key, value);
        map_.emplace(key, list_.begin());
    }
    // Returns true if a key was removed.
    bool erase(const K& key) {
        std::lock_guard<std::mutex> lk(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second);
        map_.erase(it);
        return true;
    }
    std::size_t size() const {
        std::lock_guard<std::mutex> lk(mutex_);
        return list_.size();
    }
    // Keys ordered most-recently-used first (convenient for assertions).
    std::vector<K> recencyOrder() const {
        std::lock_guard<std::mutex> lk(mutex_);
        std::vector<K> out;
        out.reserve(list_.size());
        for (const auto& kv : list_) out.push_back(kv.first);
        return out;
    }
    // Verifies the list and the map stay in sync (used by the concurrency test).
    bool consistent() const {
        std::lock_guard<std::mutex> lk(mutex_);
        if (list_.size() != map_.size()) return false;
        std::vector<K> keys;
        keys.reserve(list_.size());
        for (const auto& kv : list_) {
            if (map_.find(kv.first) == map_.end()) return false;
            keys.push_back(kv.first);
        }
        std::sort(keys.begin(), keys.end());
        return std::unique(keys.begin(), keys.end()) == keys.end();
    }
private:
    std::size_t capacity_;
    mutable std::mutex mutex_;
    List list_;   // front == most recently used
    Map map_;
};

static void testBasic() {
    LruCache<int, int> c(3);
    int v = -1;
    assert(c.size() == 0 && !c.get(1, v));
    c.put(1, 10); c.put(2, 20);
    assert(c.size() == 2 && c.get(1, v) && v == 10 && !c.get(3, v));
    assert(c.consistent());
}

static void testEvictionOrder() {
    LruCache<char, int> c(3);
    int v = -1;
    c.put('a', 1); c.put('b', 2); c.put('c', 3);
    assert(c.get('a', v) && v == 1);   // 'a' becomes the MRU entry
    c.put('d', 4);                     // evicts 'b', the LRU entry
    assert(c.recencyOrder() == std::vector<char>{'d', 'a', 'c'});
    assert(!c.get('b', v));
    assert(c.get('a', v) && v == 1);
    assert(c.get('c', v) && v == 3);
    assert(c.get('d', v) && v == 4);
    assert(c.size() == 3);
}

static void testUpdateExistingKey() {
    LruCache<std::string, int> c(3);
    int v = -1;
    c.put("a", 1); c.put("b", 2); c.put("c", 3);
    c.put("a", 111);                   // update in place, no growth
    assert(c.size() == 3);
    assert(c.get("a", v) && v == 111);
    c.put("d", 4);                     // 'b' is still the LRU entry
    assert(c.recencyOrder() == std::vector<std::string>{"d", "a", "c"});
    assert(!c.get("b", v) && c.get("a", v) && v == 111);
    assert(c.size() == 3 && c.consistent());
}

static void testErase() {
    LruCache<int, int> c(4);
    int v = -1;
    for (int i = 1; i <= 3; ++i) c.put(i, i * 100);
    assert(c.size() == 3);
    assert(c.erase(2) && !c.erase(2));  // removed once, then absent
    assert(c.size() == 2 && !c.get(2, v));
    assert(c.get(1, v) && v == 100 && c.get(3, v) && v == 300);
    c.put(4, 400); c.put(5, 500);       // freed slot gets reused
    assert(c.size() == 4 && !c.get(2, v));
    assert(c.recencyOrder() == std::vector<int>{5, 4, 3, 1});
}

static void testCapacityEdgeCases() {
    LruCache<int, int> zero(0), one(1);
    int v = -1;
    zero.put(1, 1);
    assert(zero.size() == 0 && !zero.get(1, v));
    one.put(1, 1); one.put(2, 2);
    assert(one.size() == 1 && !one.get(1, v) && one.get(2, v) && v == 2);
}

// Four threads hammer the cache; every stored key maps to itself.
static void testConcurrentAccess() {
    constexpr std::size_t kCap = 64;
    constexpr int kKeys = 25, kIters = 20000;
    LruCache<int, int> cache(kCap);
    std::atomic<long long> hits{0};
    std::vector<std::thread> pool;
    for (int t = 0; t < 4; ++t) {
        pool.emplace_back([&cache, &hits, t] {
            for (int i = 0; i < kIters; ++i) {
                const int key = t * 1000 + (i % kKeys);
                cache.put(key, key);
                int v = -1;
                if (cache.get(key, v)) {
                    assert(v == key);  // values are never corrupted
                    hits.fetch_add(1, std::memory_order_relaxed);
                }
                if ((i & 15) == 15) cache.erase(key);
                assert(cache.size() <= kCap);
            }
        });
    }
    for (auto& th : pool) th.join();
    assert(cache.size() <= kCap && cache.consistent());
    for (int t = 0; t < 4; ++t)
        for (int i = 0; i < kKeys; ++i) {
            int v = -1;
            if (cache.get(t * 1000 + i, v)) assert(v == t * 1000 + i);
        }
    assert(cache.consistent());
    std::cout << "concurrent hits: " << hits.load() << '\n';
}

int main() {
    testBasic(); testEvictionOrder(); testUpdateExistingKey();
    testErase(); testCapacityEdgeCases(); testConcurrentAccess();
    std::cout << "all LRU cache tests passed\n";
    return 0;
}
