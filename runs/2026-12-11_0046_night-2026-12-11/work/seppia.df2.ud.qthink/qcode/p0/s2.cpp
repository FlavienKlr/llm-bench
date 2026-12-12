// Thread-safe LRU cache with capacity-based eviction. C++17, standard library only.
// Build: g++ -std=c++17 -pthread -O2 lru_cache.cpp && ./a.out   (never -DNDEBUG)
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

// Fixed-capacity cache. A get() or a put() on an existing key makes that key the
// most recently used one; inserting into a full cache evicts the least recently
// used entry. Every public member is guarded by one mutex, so the cache may be
// shared freely between threads (each individual call is atomic).
template <typename K, typename V>
class LruCache {
    using Node = std::pair<K, V>;

public:
    explicit LruCache(std::size_t capacity) : capacity_(capacity) {}
    LruCache(const LruCache&) = delete;
    LruCache& operator=(const LruCache&) = delete;

    // Inserts or updates |key|, refreshing its recency. Evicts the least recently
    // used entry when the cache is full. Returns false only when capacity == 0.
    bool put(const K& key, const V& value) {
        if (capacity_ == 0) return false;
        std::lock_guard<std::mutex> lock(mutex_);
        if (auto it = index_.find(key); it != index_.end()) {
            it->second->second = value;                    // update in place
            lru_.splice(lru_.begin(), lru_, it->second);  // move to MRU slot
            return true;
        }
        if (lru_.size() >= capacity_) {                    // make room: drop LRU
            index_.erase(lru_.back().first);
            lru_.pop_back();
        }
        auto node = lru_.emplace(lru_.begin(), key, value);
        index_.emplace(key, node);
        return true;
    }

    // Copies the stored value into |out| and marks |key| most recently used.
    bool get(const K& key, V& out) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        out = it->second->second;
        lru_.splice(lru_.begin(), lru_, it->second);
        return true;
    }

    // Removes |key|; true when an entry was actually removed.
    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        lru_.erase(it->second);
        index_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return index_.size();
    }
    bool empty() const { return size() == 0; }
    std::size_t capacity() const noexcept { return capacity_; }

    void clear() {
        std::lock_guard<std::mutex> lock(mutex_);
        lru_.clear();
        index_.clear();
    }

    // Keys ordered most-recently-used first (least recently used last).
    std::vector<K> keys() const {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<K> out;
        out.reserve(lru_.size());
        for (const Node& node : lru_) out.push_back(node.first);
        return out;
    }

private:
    mutable std::mutex mutex_;
    std::list<Node> lru_;  // front() = most recently used, back() = least
    std::unordered_map<K, typename std::list<Node>::iterator> index_;
    const std::size_t capacity_;
};

// Invokes work(t) for t = 0..count-1 on separate threads, then joins them all.
template <typename Callable>
void forEachThread(int count, Callable work) {
    std::vector<std::thread> pool;
    pool.reserve(static_cast<std::size_t>(count));
    for (int t = 0; t < count; ++t) pool.emplace_back(work, t);
    for (std::thread& th : pool) th.join();
}

static void testPutGetAndEvictionOrder() {
    LruCache<int, int> cache(3);
    assert(cache.capacity() == 3 && cache.empty());
    assert(cache.put(1, 10) && cache.put(2, 20) && cache.put(3, 30));
    assert(cache.size() == 3);
    int value = 0;
    assert(cache.get(1, value) && value == 10);        // 2 becomes the victim
    assert(cache.keys() == std::vector<int>{1, 3, 2});
    assert(cache.put(4, 40));                          // evicts key 2
    assert(cache.size() == 3);
    assert(!cache.get(2, value));
    assert(cache.keys() == std::vector<int>{4, 3, 1});
    assert(cache.get(1, value) && value == 10);
    assert(cache.get(3, value) && value == 30);
    assert(cache.get(4, value) && value == 40);
}

static void testUpdateExistingKey() {
    LruCache<std::string, int> cache(2);
    assert(cache.put("alpha", 1) && cache.put("beta", 2));
    assert(cache.put("alpha", 11));                    // update: no eviction
    assert(cache.size() == 2);
    int value = 0;
    assert(cache.get("alpha", value) && value == 11);
    assert(cache.keys() == std::vector<std::string>{"alpha", "beta"});
    assert(cache.put("gamma", 3));                     // now "beta" is evicted
    assert(cache.keys() == std::vector<std::string>{"gamma", "alpha"});
    assert(!cache.get("beta", value));
}

static void testErase() {
    LruCache<int, int> cache(4);
    for (int i = 0; i < 4; ++i) assert(cache.put(i, i * i));
    assert(cache.erase(2) && !cache.erase(2));
    assert(cache.size() == 3);
    int value = -1;
    assert(!cache.get(2, value));
    assert(cache.get(3, value) && value == 9);
    assert(cache.keys() == std::vector<int>{3, 1, 0});
    cache.clear();
    assert(cache.empty() && cache.keys().empty());
    assert(cache.put(7, 49) && cache.get(7, value) && value == 49);
}

static void testRecencyAndCapacityEdgeCases() {
    LruCache<int, int> cache(2);
    cache.put(1, 1);
    cache.put(2, 2);
    int value = 0;
    assert(cache.get(1, value));                       // refresh 1, so 2 is LRU
    cache.put(3, 3);
    assert(cache.keys() == std::vector<int>{3, 1});

    LruCache<int, int> zero(0);                        // degenerate cache
    assert(!zero.put(1, 1) && zero.size() == 0 && zero.empty());
    assert(!zero.get(1, value) && !zero.erase(1));

    LruCache<int, int> one(1);
    one.put(1, 1);
    one.put(2, 2);
    assert(one.size() == 1 && one.keys() == std::vector<int>{2});
}

static void testConcurrentAccess() {
    constexpr int kThreads = 4;
    std::atomic<int> bad{0};

    // Phase 1: aggressive contention (capacity 16, evictions + erases everywhere).
    // A hit must never return a stale or corrupted value, size must never exceed
    // the capacity even while other threads insert.
    {
        LruCache<int, int> cache(16);
        forEachThread(kThreads, [&](int t) {
            for (int i = 0; i < 4000; ++i) {
                const int key = t * 100 + (i % 100);
                cache.put(key, key * 3);
                int value = -1;
                if (cache.get(key, value) && value != key * 3)
                    bad.fetch_add(1, std::memory_order_relaxed);
                const int hot = 1000 + (i % 17);       // shared, disjoint from key
                cache.put(hot, hot);
                if (i % 5 == 0) cache.erase(hot);
                if (cache.size() > cache.capacity())
                    bad.fetch_add(1, std::memory_order_relaxed);
            }
        });
        assert(cache.size() <= cache.capacity());
    }

    // Phase 2: capacity exceeds the whole 400-key working set, so nothing can be
    // evicted; every key of every thread must survive with the exact value.
    {
        LruCache<int, int> cache(1024);
        forEachThread(kThreads, [&](int t) {
            for (int i = 0; i < 2000; ++i) {
                const int key = t * 100 + (i % 100);
                cache.put(key, key * 3);
                int value = -1;
                if (!cache.get(key, value) || value != key * 3)
                    bad.fetch_add(1, std::memory_order_relaxed);
            }
        });
        assert(cache.size() == 400);
        for (int t = 0; t < kThreads; ++t)
            for (int key = t * 100; key < (t + 1) * 100; ++key) {
                int value = -1;
                assert(cache.get(key, value) && value == key * 3);
            }
        assert(cache.size() == 400);
    }
    assert(bad.load() == 0);
}

int main() {
    testPutGetAndEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testRecencyAndCapacityEdgeCases();
    testConcurrentAccess();
    std::puts("All LRU cache tests passed.");
    return 0;
}
