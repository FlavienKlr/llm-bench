// Thread-safe LRU cache (C++17) with get/put/erase, capacity eviction, and tests.
#include <cassert>
#include <atomic>
#include <cstddef>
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
    explicit LruCache(std::size_t capacity) : capacity_(capacity) {
        assert(capacity > 0 && "capacity must be positive");
    }

    LruCache(const LruCache&) = delete;
    LruCache& operator=(const LruCache&) = delete;

    bool get(const K& key, V& out) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        entries_.splice(entries_.begin(), entries_, it->second);  // promote to MRU
        out = it->second->second;
        return true;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it != index_.end()) {
            it->second->second = value;
            entries_.splice(entries_.begin(), entries_, it->second);
            return;
        }
        if (index_.size() >= capacity_) {
            index_.erase(entries_.back().first);
            entries_.pop_back();
        }
        entries_.emplace_front(key, value);
        index_.emplace(key, entries_.begin());
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        entries_.erase(it->second);
        index_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return index_.size();
    }

    bool empty() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return index_.empty();
    }

    // Snapshot of keys, most-recently-used first.
    std::vector<K> keys() const {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<K> out;
        out.reserve(entries_.size());
        for (const auto& entry : entries_) out.push_back(entry.first);
        return out;
    }

private:
    using Entry = std::pair<K, V>;
    using List = std::list<Entry>;

    std::size_t capacity_;
    mutable std::mutex mutex_;
    List entries_();                                   // front = MRU, back = LRU
    std::unordered_map<K, List::iterator> index_;      // key -> list position
};

static void testEvictionOrder() {
    LruCache<int, int> cache(2);
    int v = 0;
    cache.put(1, 10);
    cache.put(2, 20);
    assert(cache.get(1, v) && v == 10);   // 1 becomes MRU, 2 is now the LRU
    cache.put(3, 30);                     // evicts key 2
    assert(cache.size() == 2);
    assert(!cache.get(2, v));
    assert(cache.get(1, v) && v == 10);
    assert(cache.get(3, v) && v == 30);
    std::vector<int> order = cache.keys();
    assert(order.size() == 2 && order[0] == 3 && order[1] == 1);
    cache.put(4, 40);                     // evicts key 1
    assert(!cache.get(1, v));
    assert(cache.get(3, v) && v == 30);
    assert(cache.get(4, v) && v == 40);
}

static void testCapacityOneAndUpdate() {
    LruCache<std::string, int> cache(1);
    int v = 0;
    cache.put("a", 1);
    cache.put("a", 2);            // update: no growth, no eviction
    assert(cache.size() == 1);
    assert(cache.get("a", v) && v == 2);
    cache.put("b", 3);            // single slot: evicts "a"
    assert(cache.size() == 1);
    assert(!cache.get("a", v));
    assert(cache.get("b", v) && v == 3);
    assert(cache.keys() == std::vector<std::string>{"b"});
}

static void testUpdateExistingKey() {
    LruCache<std::string, int> cache(3);
    int v = 0;
    cache.put("a", 1);
    cache.put("b", 2);
    cache.put("c", 3);
    cache.put("a", 42);                 // refresh value, refresh recency
    assert(cache.size() == 3);
    assert(cache.get("a", v) && v == 42);
    std::vector<std::string> order = cache.keys();
    assert(order[0] == "a" && order[1] == "c" && order[2] == "b");
    cache.put("d", 4);                  // "b" is still the LRU
    assert(!cache.get("b", v) && cache.size() == 3);
    assert(cache.get("c", v) && v == 3);
}

static void testErase() {
    LruCache<int, int> cache(3);
    int v = 0;
    cache.put(1, 1);
    cache.put(2, 2);
    cache.put(3, 3);
    assert(!cache.erase(99));
    assert(cache.erase(2) && cache.size() == 2 && !cache.get(2, v));
    assert(cache.get(1, v) && v == 1);
    assert(cache.get(3, v) && v == 3);
    cache.erase(1);
    cache.erase(3);
    assert(!cache.erase(1));
    assert(cache.empty() && cache.size() == 0);
    cache.put(7, 7);
    assert(cache.size() == 1 && cache.get(7, v) && v == 7);
}

static void testConcurrentAccess() {
    constexpr std::size_t kCapacity = 32;
    constexpr int kThreads = 4;
    constexpr int kIterations = 5000;
    LruCache<int, int> cache(kCapacity);
    std::atomic<bool> ok{true};
    std::atomic<long> ops{0};
    std::vector<std::thread> workers;
    workers.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t) {
        workers.emplace_back([&cache, &ok, &ops, t] {
            int v = 0;
            for (int i = 0; i < kIterations; ++i) {
                const int key = t * kIterations + (i % 500);  // per-thread key space
                cache.put(key, key * 10);
                if (cache.get(key, v) && v != key * 10) ok = false;  // no torn values
                if ((i & 7) == 0) cache.erase(key);
                if (cache.empty()) ok = false;
                ops.fetch_add(1, std::memory_order_relaxed);
            }
        });
    }
    for (std::thread& w : workers) w.join();
    assert(ok.load());
    assert(ops.load() == static_cast<long>(kThreads) * kIterations);
    assert(cache.size() <= kCapacity && cache.size() > 0);
    for (int key : cache.keys()) assert(key >= 0 && key < kThreads * kIterations);
}

int main() {
    testEvictionOrder();
    testCapacityOneAndUpdate();
    testUpdateExistingKey();
    testErase();
    testConcurrentAccess();
    return 0;
}
