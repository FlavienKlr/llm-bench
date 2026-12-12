// Thread-safe LRU cache in C++17.
// Usage: compile with e.g.  g++ -std=c++17 -pthread lru.cpp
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
class LruCache {
public:
    using List = std::list<std::pair<Key, Value>>;

    explicit LruCache(std::size_t capacity) : capacity_(capacity) {}

    // Returns false if absent. Marks the key most-recently-used on success.
    bool get(const Key& key, Value& out) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        items_.splice(items_.begin(), items_, it->second);  // O(1) refresh
        out = it->second->second;
        return true;
    }

    // Inserts or updates; evicts the least-recently-used entry when full.
    void put(const Key& key, const Value& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (capacity_ == 0) return;  // zero-capacity cache stores nothing
        auto it = index_.find(key);
        if (it != index_.end()) {    // update existing key, no size change
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        if (items_.size() >= capacity_) {
            index_.erase(items_.back().first);
            items_.pop_back();
        }
        items_.emplace_front(key, value);
        index_.emplace(key, items_.begin());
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

    std::size_t capacity() const { return capacity_; }

    std::vector<Key> keys() const {  // most-recently-used first (test helper)
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<Key> out;
        out.reserve(items_.size());
        for (const auto& kv : items_) out.push_back(kv.first);
        return out;
    }

private:
    mutable std::mutex mutex_;
    List items_;  // front == MRU, back == LRU
    std::unordered_map<Key, typename List::iterator> index_;
    std::size_t capacity_;
};

static void test_put_get_erase() {
    LruCache<int, std::string> c(4);
    std::string v;
    c.put(1, "one");
    assert(c.size() == 1 && c.get(1, v) && v == "one");
    assert(!c.get(99, v));
    assert(c.erase(1));
    assert(!c.erase(1) && c.size() == 0);
}

static void test_eviction_order() {
    LruCache<std::string, int> c(3);
    std::string v;
    c.put("a", 1); c.put("b", 2); c.put("c", 3);
    assert(c.keys() == std::vector<std::string>({"c", "b", "a"}));
    assert(c.get("a", v) && v == 1);          // "a" becomes MRU
    c.put("d", 4);                            // evicts "b" (now LRU)
    assert(c.keys() == std::vector<std::string>({"d", "c", "a"}));
    assert(!c.get("b", v));
    c.put("e", 5);                            // evicts "c"
    assert(!c.get("c", v) && c.get("e", v));
    assert(c.size() == 3);
}

static void test_update_existing_key() {
    LruCache<int, std::string> c(2);
    std::string v;
    c.put(1, "one"); c.put(2, "two");
    c.put(1, "ONE");                            // update, not insert
    assert(c.size() == 2 && c.get(1, v) && v == "ONE");
    c.put(3, "three");                          // "2" is LRU after the update
    assert(!c.get(2, v));
    assert(c.get(1, v) && v == "ONE" && c.get(3, v));
}

static void test_capacity_edge_cases() {
    LruCache<int, int> zero(0);
    zero.put(1, 1);
    assert(zero.size() == 0);
    LruCache<int, int> one(1);
    int v = 0;
    one.put(1, 1); one.put(2, 2); one.put(3, 3);
    assert(one.size() == 1 && !one.get(1, v) && !one.get(2, v) && one.get(3, v));
    one.put(3, 33);
    assert(one.get(3, v) && v == 33 && one.size() == 1);
}

static void test_concurrent_access() {
    constexpr int kThreads = 4, kIters = 20000, kShared = 16;
    LruCache<int, int> cache(kThreads * 16 + kShared);
    const std::size_t cap = cache.capacity();
    std::vector<std::thread> threads;
    threads.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t) {
        threads.emplace_back([&cache, t] {
            for (int i = 0; i < kIters; ++i) {
                int key = t * 1000 + i % 1000;  // own key space
                cache.put(key, key * 10 + t);
                int got = 0;
                (void)cache.get(key, got);
                if (i % 5 == 0) (void)cache.erase(key);
                int s = i % kShared;            // shared, contended keys
                cache.put(s, s);
                (void)cache.get(s, got);
                if (i % 256 == 0) assert(cache.size() <= cap);
            }
        });
    }
    for (auto& th : threads) th.join();
    assert(cache.size() <= cap);

    // Refill deterministically: exactly `cap` keys must all survive.
    std::vector<int> expected;
    for (int t = 0; t < kThreads; ++t)
        for (int i = 0; i < cap / kThreads; ++i) {
            int key = 1000000 + t * 1000 + i;
            cache.put(key, key);
            expected.push_back(key);
        }
    assert(cache.size() == cap);
    auto keys = cache.keys();
    assert(keys.size() == expected.size());
    std::vector<int> sorted = keys;
    std::sort(sorted.begin(), sorted.end());
    assert(std::adjacent_find(sorted.begin(), sorted.end()) == sorted.end());
    for (int key : expected) {
        int got = 0;
        assert(cache.get(key, got) && got == key);
    }
}

int main() {
    test_put_get_erase();
    test_eviction_order();
    test_update_existing_key();
    test_capacity_edge_cases();
    test_concurrent_access();
    return 0;
}
