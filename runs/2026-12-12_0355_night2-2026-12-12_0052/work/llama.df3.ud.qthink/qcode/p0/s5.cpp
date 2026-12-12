// Thread-safe LRU cache in C++17, with unit tests in main().
#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <optional>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename K, typename V>
class LruCache {
    using List = std::list<std::pair<K, V>>;  // front == most recently used
public:
    explicit LruCache(std::size_t capacity) : capacity_(capacity) {}
    LruCache(const LruCache&) = delete;
    LruCache& operator=(const LruCache&) = delete;

    // Returns the value and marks the entry most-recently-used, or nullopt.
    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = index_.find(key);
        if (it == index_.end()) return std::nullopt;
        items_.splice(items_.begin(), items_, it->second);  // O(1) recency bump
        return it->second->second;
    }

    // Inserts or updates a key; evicts the least-recently-used entry if full.
    void put(K key, V value) {
        std::lock_guard<std::mutex> lock(mtx_);
        if (capacity_ == 0) return;
        auto it = index_.find(key);
        if (it != index_.end()) {
            it->second->second = std::move(value);
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        if (index_.size() >= capacity_) {
            index_.erase(items_.back().first);
            items_.pop_back();
        }
        items_.emplace_front(std::move(key), std::move(value));
        index_.emplace(items_.front().first, items_.begin());
    }

    // Returns true if the key was present and removed.
    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        items_.erase(it->second);
        index_.erase(it);
        return true;
    }

    std::size_t size() const { std::lock_guard<std::mutex> l(mtx_); return index_.size(); }
    std::size_t capacity() const { return capacity_; }

    // Snapshot of keys, most-recently-used first (used by the tests).
    std::vector<K> order() const {
        std::lock_guard<std::mutex> lock(mtx_);
        std::vector<K> out;
        out.reserve(items_.size());
        for (const auto& kv : items_) out.push_back(kv.first);
        return out;
    }

private:
    std::size_t capacity_;
    mutable std::mutex mtx_;
    List items_;
    std::unordered_map<K, typename List::iterator> index_;
};

static void testEvictionOrder() {
    LruCache<int, int> c(3);
    c.put(1, 100); c.put(2, 200); c.put(3, 300);
    assert(c.size() == 3);
    assert(c.get(1) == 100);                 // 1 becomes MRU, so 2 is LRU
    c.put(4, 400);                           // evicts 2
    assert(!c.get(2).has_value());
    assert(c.size() == 3);
    assert((c.order() == std::vector<int>{4, 1, 3}));
    c.put(5, 500);                           // evicts 3
    assert((c.order() == std::vector<int>{5, 4, 1}));
    assert(!c.get(3) && c.get(1) == 100 && c.get(4) == 400 && c.get(5) == 500);
}

static void testUpdateExistingKey() {
    LruCache<int, int> c(3);
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    c.put(1, 11);                            // in-place update + recency bump
    assert(c.size() == 3);
    assert(c.get(1) == 11);
    assert((c.order() == std::vector<int>{1, 3, 2}));
    c.put(4, 4);                             // evicts 2
    assert(!c.get(2) && c.get(1) == 11 && c.get(3) == 3 && c.get(4) == 4);
}

static void testErase() {
    LruCache<int, int> c(3);
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    assert(c.erase(2));
    assert(!c.erase(2));
    assert(c.size() == 2 && !c.get(2));
    assert((c.order() == std::vector<int>{3, 1}));
    c.put(4, 4);                             // evicts LRU = 1
    assert(!c.get(1) && c.get(3) == 3 && c.get(4) == 4);
    assert(c.erase(3) && c.erase(4) && c.size() == 0);
    c.put(9, 9);
    assert(c.get(9) == 9);
}

static void testZeroCapacity() {
    LruCache<int, int> c(0);
    c.put(1, 1);
    assert(c.size() == 0 && !c.get(1) && !c.erase(1));
}

// 4 threads with disjoint keys and a roomy cache: nothing is ever evicted.
static void testConcurrentNoEviction() {
    constexpr int kThreads = 4, kPer = 400;
    LruCache<int, int> c(kThreads * kPer + 8);
    std::vector<std::thread> ts;
    for (int t = 0; t < kThreads; ++t)
        ts.emplace_back([&c, t] {
            for (int i = 0; i < kPer; ++i) {
                const int key = t * kPer + i;
                c.put(key, key * 10);
                assert(c.get(key) == key * 10);
            }
        });
    for (auto& th : ts) th.join();
    assert(c.size() == static_cast<std::size_t>(kThreads * kPer));
    for (int key = 0; key < kThreads * kPer; ++key) assert(c.get(key) == key * 10);
}

// 4 threads hammering a tiny cache: concurrent eviction, updates and erases.
static void testConcurrentEvictAndErase() {
    constexpr int kThreads = 4, kOps = 5000, kKeys = 60, kCap = 16;
    LruCache<int, int> c(kCap);
    std::vector<std::thread> ts;
    for (int t = 0; t < kThreads; ++t)
        ts.emplace_back([&c, t] {
            for (int i = 0; i < kOps; ++i) {
                const int key = (i * 7 + t * 13) % kKeys;
                c.put(key, key);             // value always equals its key
                const auto v = c.get(key);
                assert(!v.has_value() || *v == key);   // never a stale pair
                if (i % 5 == 0) c.erase(key);
                assert(c.size() <= static_cast<std::size_t>(kCap));
            }
        });
    for (auto& th : ts) th.join();
    assert(c.size() <= static_cast<std::size_t>(kCap));
    const std::vector<int> o = c.order();    // must be consistent and duplicate-free
    assert(o.size() == c.size());
    for (std::size_t i = 0; i < o.size(); ++i)
        for (std::size_t j = i + 1; j < o.size(); ++j) assert(o[i] != o[j]);
    for (int key = 0; key < kKeys; ++key) {
        const auto v = c.get(key);
        assert(!v.has_value() || *v == key);
    }
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testZeroCapacity();
    testConcurrentNoEviction();
    testConcurrentEvictAndErase();
    return 0;
}
