// Thread-safe LRU cache with unit tests. C++17, no external deps.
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

template <typename K, typename V>
class LruCache {
public:
    explicit LruCache(std::size_t capacity) : capacity_(capacity) {}

    LruCache(const LruCache&) = delete;
    LruCache& operator=(const LruCache&) = delete;

    // Insert or update; the key becomes most-recently-used; LRU entry evicted
    // when the capacity would be exceeded. capacity_ == 0 disables the cache.
    void put(const K& key, const V& value) {
        if (capacity_ == 0) return;
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {                 // update in place + promote
            it->second->second = value;
            lru_.splice(lru_.begin(), lru_, it->second);
            return;
        }
        if (map_.size() >= capacity_) {         // evict least-recently-used
            map_.erase(lru_.back().first);
            lru_.pop_back();
        }
        lru_.emplace_front(key, value);
        map_.emplace(key, lru_.begin());
    }

    // Returns the value and promotes the entry; std::nullopt when absent.
    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        lru_.splice(lru_.begin(), lru_, it->second);
        return it->second->second;
    }

    bool contains(const K& key) const {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.find(key) != map_.end();
    }

    // Removes a key; true if the key was present.
    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        lru_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.size();
    }
    bool empty() const { return size() == 0; }
    std::size_t capacity() const { return capacity_; }

    // Snapshot for tests/debug: keys ordered most-recently-used first.
    std::vector<K> keysMRUFirst() const {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<K> out;
        out.reserve(lru_.size());
        for (const auto& kv : lru_) out.push_back(kv.first);
        return out;
    }

private:
    mutable std::mutex mutex_;
    std::size_t capacity_;
    std::list<std::pair<K, V>> lru_;  // front == most recently used
    using ListIt = typename std::list<std::pair<K, V>>::iterator;
    std::unordered_map<K, ListIt> map_;
};

static void testEvictionOrder() {
    LruCache<int, int> c(3);
    c.put(1, 10); c.put(2, 20); c.put(3, 30);
    assert(c.size() == 3);
    assert(c.get(1) == 10);                    // 1 becomes MRU: order 1,3,2
    assert(c.keysMRUFirst() == std::vector<int>({1, 3, 2}));
    c.put(4, 40);                              // evicts LRU key 2
    assert(c.keysMRUFirst() == std::vector<int>({4, 1, 3}));
    assert(!c.get(2));
    assert(c.get(1) == 10 && c.get(3) == 30 && c.get(4) == 40);
    assert(c.size() == 3);
    assert(!c.contains(2));
}

static void testUpdateExistingKey() {
    LruCache<std::string, std::string> c(2);
    c.put("a", "x");
    c.put("a", "y");                           // overwrite, no growth
    assert(c.size() == 1);
    assert(*c.get("a") == "y");
    c.put("b", "z");                           // order: b, a
    c.put("a", "w");                           // update keeps 'a' as MRU
    assert(c.size() == 2);
    c.put("c", "!");                           // evicts 'b'
    assert(!c.get("b"));
    assert(*c.get("a") == "w" && *c.get("c") == "!");
}

static void testErase() {
    LruCache<int, int> c(3);
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    assert(c.erase(2));
    assert(!c.erase(2));                       // idempotent
    assert(c.size() == 2);
    assert(!c.get(2));
    c.put(4, 4);                               // order: 4,3,1 (no eviction yet)
    assert(c.get(1) == 1);
    c.put(5, 5);                               // evicts 1
    assert(!c.get(1) && c.get(3) && c.get(4) && c.get(5));
    c.erase(3);
    c.put(3, 33);                              // re-insert after erase
    assert(c.get(3) == 33 && c.size() == 3);
    LruCache<int, int> zero(0);
    zero.put(1, 1);
    assert(zero.empty() && !zero.get(1));      // capacity 0 stores nothing
}

static void testConcurrentAccess() {
    constexpr int kThreads = 4, kOps = 5000, kCapacity = 50, kSpan = 300;
    LruCache<int, int> cache(kCapacity);
    std::vector<std::thread> threads;
    threads.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t) {
        threads.emplace_back([&cache, t] {
            for (int i = 0; i < kOps; ++i) {
                const int key = t * 1000 + (i % kSpan);
                cache.put(key, i);
                (void)cache.get(key);
                if (i % 7 == 0) (void)cache.erase(key);
                if (i % 101 == 0) (void)cache.keysMRUFirst();
                assert(cache.size() <= cache.capacity());  // global invariant
            }
        });
    }
    for (std::thread& th : threads) th.join();
    assert(cache.size() <= static_cast<std::size_t>(kCapacity));
    assert(!cache.empty());
    assert(cache.keysMRUFirst().size() == cache.size());
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrentAccess();
    std::cout << "All LRU cache tests passed\n";
    return 0;
}
