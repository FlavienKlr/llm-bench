#include <algorithm>
#include <atomic>
#include <cassert>
#include <cstddef>
#include <cstdio>
#include <list>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Thread-safe LRU cache with a fixed capacity: inserting a key that is not
// present evicts the least recently used entries until the new key fits.
template <typename Key, typename Value>
class LruCache {
public:
    using List = std::list<std::pair<Key, Value>>;

    explicit LruCache(std::size_t capacity) : capacity_(capacity) {}

    void put(const Key& key, const Value& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (auto it = index_.find(key); it != index_.end()) {   // existing key: update
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);  // promote to most recent
            return;
        }
        if (capacity_ == 0) return;                             // nothing is storable
        while (order_.size() >= capacity_) {                     // drop LRU entries
            index_.erase(order_.back().first);
            order_.pop_back();
        }
        order_.emplace_front(key, value);
        index_.emplace(key, order_.begin());
    }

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

    bool contains(const Key& key) const {  // does not disturb recency order
        std::lock_guard<std::mutex> lock(mutex_);
        return index_.find(key) != index_.end();
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return index_.size();
    }

    std::vector<Key> keys() const {  // most recently used first
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<Key> out;
        out.reserve(order_.size());
        for (const auto& kv : order_) out.push_back(kv.first);
        return out;
    }

private:
    mutable std::mutex mutex_;
    List order_;  // front = most recently used, back = least recently used
    std::unordered_map<Key, typename List::iterator> index_;
    std::size_t capacity_;
};

static void testEvictionOrder() {
    LruCache<int, int> c(3);
    c.put(1, 10); c.put(2, 20); c.put(3, 30);
    assert((c.keys() == std::vector<int>{3, 2, 1}));
    assert(c.size() == 3);
    int v = 0;
    assert(c.get(1, v) && v == 10);  // reading 1 makes it the most recent
    assert((c.keys() == std::vector<int>{1, 3, 2}));
    c.put(4, 40);                    // 2 is now LRU and gets evicted
    assert(!c.contains(2) && c.size() == 3);
    assert((c.keys() == std::vector<int>{4, 1, 3}));
    c.put(5, 50);                    // 3 is now LRU and gets evicted
    assert((c.keys() == std::vector<int>{5, 4, 1}));
    assert(!c.contains(3) && c.contains(1) && c.contains(5));
}

static void testUpdateExistingKey() {
    LruCache<int, int> c(2);
    c.put(1, 1); c.put(2, 2);
    int v = 0;
    assert(c.get(1, v) && v == 1);
    c.put(1, 100);  // overwrite: value replaced, size unchanged, key promoted
    assert(c.size() == 2);
    assert(c.get(1, v) && v == 100);
    assert((c.keys() == std::vector<int>{1, 2}));
    c.put(3, 3);    // 2 was the LRU key and is evicted
    assert((c.keys() == std::vector<int>{3, 1}));
    assert(!c.contains(2));
}

static void testErase() {
    LruCache<int, int> c(3);
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    assert(c.erase(2) && c.size() == 2 && !c.contains(2));
    assert(!c.erase(2) && !c.erase(99));  // missing keys report false
    c.put(4, 4);                          // 1 is LRU and gets evicted
    assert((c.keys() == std::vector<int>{4, 3}) && !c.contains(1));
    assert(c.erase(4) && c.erase(3) && c.erase(1) && c.size() == 0);
    assert(c.keys().empty());
    c.put(7, 7);  // cache is still usable after being emptied
    assert((c.keys() == std::vector<int>{7}));
}

static void testEdgeCapacities() {
    LruCache<int, int> zero(0);
    zero.put(1, 1);
    assert(zero.size() == 0 && !zero.contains(1) && zero.keys().empty());
    LruCache<int, int> one(1);
    one.put(1, 1); one.put(2, 2); one.put(2, 22);
    assert((one.keys() == std::vector<int>{2}) && one.size() == 1);
    int v = 0;
    assert(one.get(2, v) && v == 22);
}

static void testGenericTypes() {
    LruCache<std::string, std::size_t> c(2);
    c.put("alpha", 1); c.put("beta", 2);
    std::size_t n = 0;
    assert(c.get("alpha", n) && n == 1);
    c.put("gamma", 3);  // "beta" is LRU and gets evicted
    assert(!c.contains("beta") && c.contains("alpha") && c.contains("gamma"));
    assert(c.erase("gamma") && c.size() == 1);
}

static void testConcurrentAccess() {
    constexpr std::size_t kCapacity = 64;
    LruCache<int, int> cache(kCapacity);
    for (int i = 0; i < 500; ++i) cache.put(i, i);
    assert(cache.size() == kCapacity);
    std::atomic<int> hits{0};
    std::vector<std::thread> workers;
    for (int t = 0; t < 4; ++t) {
        workers.emplace_back([&cache, &hits, t] {
            unsigned s = 1234u + 7919u * static_cast<unsigned>(t);
            for (int i = 0; i < 5000; ++i) {
                s = s * 1664525u + 1013904223u;
                const int key = static_cast<int>((s >> 8) % 400);
                switch ((s >> 16) % 4) {
                    case 0: case 1: cache.put(key, key * 10); break;
                    case 2: { int v = 0; if (cache.get(key, v)) { assert(v == key * 10); hits++; } } break;
                    default: cache.erase(key); break;
                }
            }
        });
    }
    for (auto& w : workers) w.join();
    assert(hits.load() > 0);
    const std::vector<int> keys = cache.keys();
    assert(keys.size() == cache.size() && keys.size() <= kCapacity);
    std::vector<int> sorted = keys;
    std::sort(sorted.begin(), sorted.end());
    assert(std::unique(sorted.begin(), sorted.end()) == sorted.end());  // no duplicates
    int v = 0;
    for (int k : keys) assert(cache.get(k, v) && v == k * 10);  // values stayed intact
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testEdgeCapacities();
    testGenericTypes();
    testConcurrentAccess();
    std::printf("All LRU cache tests passed.\n");
    return 0;
}
