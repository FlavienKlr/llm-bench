// Thread-safe LRU cache template (C++17) with unit tests.
// Build: g++ -std=c++17 -O2 -pthread lru.cpp    (also worth: -fsanitize=thread)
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
    explicit LRUCache(std::size_t capacity) : cap_(capacity) {}
    LRUCache(const LRUCache&) = delete;
    LRUCache& operator=(const LRUCache&) = delete;

    // True on hit: copies value to *out and marks key most-recently-used.
    bool get(const Key& key, Value& out) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = entries_.find(key);
        if (it == entries_.end()) return false;
        order_.splice(order_.begin(), order_, it->second.node);
        out = it->second.value;
        return true;
    }

    // Inserts or updates; evicts least-recently-used entries beyond capacity.
    void put(const Key& key, const Value& value) {
        if (cap_ == 0) return;
        std::lock_guard<std::mutex> lock(mutex_);
        if (auto it = entries_.find(key); it != entries_.end()) {
            it->second.value = value;
            order_.splice(order_.begin(), order_, it->second.node);
            return;
        }
        order_.push_front(key);
        entries_.emplace(key, Entry{value, order_.begin()});
        while (entries_.size() > cap_) {
            const Key victim = order_.back();
            order_.pop_back();
            entries_.erase(victim);
        }
    }

    bool erase(const Key& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = entries_.find(key);
        if (it == entries_.end()) return false;
        order_.erase(it->second.node);
        entries_.erase(it);
        return true;
    }

    std::size_t size() const { std::lock_guard<std::mutex> l(mutex_); return entries_.size(); }
    bool empty() const { return size() == 0; }
    std::size_t capacity() const { return cap_; }
    bool contains(const Key& key) const {
        std::lock_guard<std::mutex> lock(mutex_);
        return entries_.find(key) != entries_.end();
    }

    // Test/introspection helper: keys ordered least-recently-used first.
    std::vector<Key> keysLeastToMostRecent() const {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<Key> out;
        out.reserve(order_.size());
        for (auto it = order_.rbegin(); it != order_.rend(); ++it) out.push_back(*it);
        return out;
    }

private:
    struct Entry { Value value; std::list<Key>::iterator node; };
    std::size_t cap_;
    mutable std::mutex mutex_;
    std::list<Key> order_;                        // front = MRU, back = LRU
    std::unordered_map<Key, Entry> entries_;
};

namespace {

void testEvictionOrder() {
    LRUCache<int, int> cache(3);
    cache.put(1, 100); cache.put(2, 200); cache.put(3, 300);
    assert(cache.size() == 3);
    assert(cache.keysLeastToMostRecent() == std::vector<int>({2, 3, 1}));
    cache.put(4, 400);                                    // evicts key 2
    assert(!cache.contains(2));
    assert(cache.keysLeastToMostRecent() == std::vector<int>({3, 1, 4}));
    int v = 0;
    assert(cache.get(3, v) && v == 300);                  // 3 becomes MRU
    cache.put(5, 500);                                    // evicts key 1
    assert(!cache.contains(1) && cache.contains(3) && cache.contains(5));
    assert(cache.keysLeastToMostRecent() == std::vector<int>({4, 3, 5}));
}

void testUpdateExistingKey() {
    LRUCache<std::string, int> cache(2);
    cache.put("a", 1); cache.put("b", 2);
    cache.put("a", 42);                                   // update, no eviction
    assert(cache.size() == 2);
    assert(cache.keysLeastToMostRecent() == std::vector<std::string>({"b", "a"}));
    int v = 0;
    assert(cache.get("a", v) && v == 42);
    cache.put("c", 3);                                    // evicts "b"
    assert(!cache.contains("b") && cache.contains("a") && cache.contains("c"));
}

void testGetRefreshesRecency() {
    LRUCache<int, int> cache(3);
    cache.put(1, 1); cache.put(2, 2); cache.put(3, 3);
    int v = 0;
    assert(cache.get(1, v) && v == 1);
    cache.put(4, 4);
    assert(!cache.contains(2) && cache.contains(1));
}

void testErase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 1); cache.put(2, 2); cache.put(3, 3);
    assert(!cache.erase(99));
    assert(cache.erase(1) && cache.size() == 2 && !cache.contains(1));
    cache.put(4, 4);                                      // evicts 2
    assert(!cache.contains(2) && cache.contains(3) && cache.contains(4));
    cache.erase(3); cache.erase(4);
    assert(cache.empty() && cache.size() == 0);
    cache.put(7, 7);
    assert(cache.contains(7));
}

void testDegenerateCapacities() {
    LRUCache<int, int> zero(0);
    zero.put(1, 1);
    int v = 5;
    assert(zero.empty() && !zero.contains(1) && !zero.get(1, v) && v == 5);
    LRUCache<int, int> one(1);
    one.put(1, 1); one.put(2, 2);
    assert(one.size() == 1 && !one.contains(1) && one.contains(2));
}

void testConcurrentReadWrite() {
    constexpr int kThreads = 4, kPerThread = 100, kShared = 10;
    LRUCache<int, int> cache(kThreads * kPerThread + kShared);  // no eviction expected
    for (int i = 0; i < kShared; ++i) cache.put(100000 + i, i);
    std::vector<std::thread> workers;
    workers.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t) {
        workers.emplace_back([&cache, t] {
            for (int i = 0; i < kPerThread; ++i) {
                const int key = t * kPerThread + i;
                cache.put(key, key * 2);
                int v = 0;
                assert(cache.get(key, v) && v == key * 2);
                const int shared = 100000 + (i % kShared);
                int s = -1;
                assert(cache.get(shared, s) && s == i % kShared);
            }
        });
    }
    for (auto& w : workers) w.join();
    assert(cache.size() == kThreads * kPerThread + kShared);
    for (int t = 0; t < kThreads; ++t) {
        for (int i = 0; i < kPerThread; ++i) {
            int v = 0;
            assert(cache.get(t * kPerThread + i, v) && v == (t * kPerThread + i) * 2);
        }
    }
}

void testConcurrentEvictionAndErase() {
    constexpr int kThreads = 4, kIters = 300, kCap = 64;
    LRUCache<int, int> cache(kCap);                       // heavy eviction contention
    std::vector<std::thread> workers;
    workers.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t) {
        workers.emplace_back([&cache, t] {
            for (int i = 0; i < kIters; ++i) {
                const int key = t * 1000 + i;
                cache.put(key, i);
                (void)cache.contains(key);
                if (i % 3 == 0) cache.erase(key);
                int v = 0;
                (void)cache.get(key, v);
                (void)cache.keysLeastToMostRecent().size();
            }
        });
    }
    for (auto& w : workers) w.join();
    assert(cache.size() <= kCap && !cache.empty());
}

}  // namespace

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testGetRefreshesRecency();
    testErase();
    testDegenerateCapacities();
    testConcurrentReadWrite();
    testConcurrentEvictionAndErase();
    return 0;
}
