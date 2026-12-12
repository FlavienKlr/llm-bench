// Thread-safe LRU cache (C++17) with unit tests.
// Build: g++ -std=c++17 -O2 -pthread lru_cache.cpp
#include <atomic>
#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename Key, typename Value>
class LRUCache {
public:
    using Item = std::pair<Key, Value>;
    using Iter = typename std::list<Item>::iterator;

    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    LRUCache(const LRUCache&) = delete;
    LRUCache& operator=(const LRUCache&) = delete;

    // True if found; promotes the key to most-recently-used on a hit.
    bool get(const Key& key, Value& out) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        items_.splice(items_.begin(), items_, it->second);
        out = it->second->second;
        return true;
    }

    // Inserts or overwrites; overwrite refreshes recency without growing the cache.
    void put(const Key& key, const Value& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it != index_.end()) {
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        items_.emplace_front(key, value);
        index_.emplace(key, items_.begin());
        while (items_.size() > capacity_) {  // drop least-recently-used (back)
            index_.erase(items_.back().first);
            items_.pop_back();
        }
    }

    bool erase(const Key& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        items_.erase(it->second);
        index_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return items_.size();
    }

    bool empty() const { return size() == 0; }

private:
    std::list<Item> items_;                // front == most recently used
    std::unordered_map<Key, Iter> index_;
    std::size_t capacity_;
    mutable std::mutex mutex_;
};

static void testEvictionOrder() {
    LRUCache<int, int> c(3);
    c.put(1, 10); c.put(2, 20); c.put(3, 30);
    int v = 0;
    assert(c.get(1, v) && v == 10);   // 1 is now the most recently used
    c.put(4, 40);                     // must evict 2, the least recently used
    assert(c.size() == 3);
    assert(!c.get(2, v));
    assert(c.get(1, v) && v == 10);
    assert(c.get(3, v) && v == 30);
    assert(c.get(4, v) && v == 40);

    LRUCache<std::string, int> s(2);   // string keys, strict order checks
    s.put("a", 1); s.put("b", 2);
    assert(s.get("a", v) && v == 1);
    s.put("c", 3);                     // evicts "b"
    assert(s.size() == 2);
    assert(!s.get("b", v));
    assert(s.get("a", v) && v == 1);
    assert(s.get("c", v) && v == 3);
}

static void testUpdateExistingKey() {
    LRUCache<int, std::string> c(2);
    c.put(1, "one"); c.put(2, "two");
    c.put(1, "uno");                   // update, not an eviction
    std::string s;
    assert(c.size() == 2);
    assert(c.get(1, s) && s == "uno");
    c.put(2, "dos");                   // overwrite; order becomes [2,1]
    assert(c.size() == 2);
    assert(c.get(2, s) && s == "dos");
    c.put(3, "tres");                  // evicts key 1
    assert(c.size() == 2);
    assert(!c.get(1, s));
    assert(c.get(3, s) && s == "tres");
}

static void testErase() {
    LRUCache<int, int> c(4);
    for (int i = 0; i < 4; ++i) c.put(i, i * i);
    int v = 0;
    assert(c.erase(2) && c.size() == 3);
    assert(!c.get(2, v));
    assert(!c.erase(2));               // double erase
    assert(!c.erase(99));              // missing key
    c.put(2, 22);                      // re-insert works
    assert(c.get(2, v) && v == 22);
    assert(c.size() == 4);
    c.put(5, 25);                      // evicts key 0 (oldest untouched)
    assert(!c.get(0, v));
    assert(c.get(3, v) && v == 9);

    LRUCache<int, int> empty(2);
    assert(empty.empty() && !empty.get(1, v) && !empty.erase(1));
    LRUCache<int, int> zero(0);
    zero.put(1, 1);
    assert(zero.size() == 0 && zero.empty() && !zero.get(1, v));
}

static void testConcurrentAccess() {
    const int kKeys = 200, kIters = 2000, kThreads = 4;
    LRUCache<int, int> cache(32);      // values always equal their key
    std::atomic<long long> hits{0}, misses{0}, erases{0};
    std::vector<std::thread> threads;
    threads.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t) {
        threads.emplace_back([&cache, &hits, &misses, &erases, t] {
            for (int i = 0; i < kIters; ++i) {
                const int key = (t * 7919 + i * 31) % kKeys;
                int value = -1;
                if (cache.get(key, value)) {
                    assert(value == key);   // no torn/lost updates
                    ++hits;
                } else {
                    ++misses;
                }
                cache.put(key, key);
                if (i % 17 == 0) { cache.erase((key + 1) % kKeys); ++erases; }
                assert(cache.size() <= 32);
            }
        });
    }
    for (auto& th : threads) th.join();
    assert(cache.size() > 0 && cache.size() <= 32);
    assert(hits > 0 && misses > 0 && erases > 0);
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrentAccess();
    return 0;
}
