// Thread-safe LRU cache. Build: g++ -std=c++17 -O2 -pthread lru_cache.cpp
#include <cassert>
#include <cstddef>
#include <cstdio>
#include <list>
#include <mutex>
#include <optional>
#include <random>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Fixed-capacity least-recently-used cache. Every public member is safe to
// call concurrently; one mutex guards all of the mutable state.
template <typename Key, typename Value>
class LruCache {
  public:
    using Node = std::pair<Key, Value>;
    using Index = std::unordered_map<Key, typename std::list<Node>::iterator>;

    explicit LruCache(std::size_t capacity) : cap_(capacity) {
        assert(capacity > 0 && "LruCache capacity must be positive");
    }
    LruCache(const LruCache&) = delete;
    LruCache& operator=(const LruCache&) = delete;

    // Copies the value stored under key and marks it most recently used,
    // or returns nullopt if the key is absent.
    std::optional<Value> get(const Key& key) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return std::nullopt;
        items_.splice(items_.begin(), items_, it->second);  // O(1) MRU bump
        return it->second->second;
    }

    // Inserts or updates key, evicting the least recently used entry when full.
    void put(const Key& key, const Value& value) {
        std::lock_guard<std::mutex> lk(mu_);
        if (auto it = index_.find(key); it != index_.end()) {  // update in place
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        while (items_.size() >= cap_) {   // drop the least recently used entry
            index_.erase(items_.back().first);
            items_.pop_back();
        }
        items_.emplace_front(key, value);
        index_.emplace(key, items_.begin());
    }

    // Removes key; true if it was present.
    bool erase(const Key& key) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        items_.erase(it->second);
        index_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lk(mu_);
        return index_.size();
    }
    bool empty() const { return size() == 0; }
    std::size_t capacity() const { return cap_; }

    void clear() {
        std::lock_guard<std::mutex> lk(mu_);
        items_.clear();
        index_.clear();
    }

    // Keys ordered most- to least-recently used (diagnostics and tests).
    std::vector<Key> order() const {
        std::lock_guard<std::mutex> lk(mu_);
        std::vector<Key> out;
        out.reserve(items_.size());
        for (const Node& n : items_) out.push_back(n.first);
        return out;
    }

  private:
    mutable std::mutex mu_;
    const std::size_t cap_;
    std::list<Node> items_;  // front = most recent, back = least recent
    Index index_;
};

static void testPutGetAndMiss() {
    LruCache<int, std::string> c(2);
    assert(c.empty() && c.size() == 0 && c.capacity() == 2);
    c.put(1, "one"); c.put(2, "two");
    assert(c.size() == 2);
    assert(c.get(1).value() == "one" && c.get(2).value() == "two");
    assert(!c.get(3).has_value() && c.get(3) == std::nullopt);
}

static void testEvictionOrder() {
    LruCache<int, int> c(3);
    c.put(1, 10); c.put(2, 20); c.put(3, 30);
    assert(c.order() == std::vector<int>{3, 2, 1});   // 3 is the newest
    assert(c.get(1).value() == 10);                   // 1 becomes the newest
    assert(c.order() == std::vector<int>{1, 3, 2});
    c.put(4, 40);                                     // evicts LRU key 2
    assert(c.get(2) == std::nullopt && c.size() == 3);
    assert(c.get(3).value() == 30 && c.get(4).value() == 40);  // now {4, 3, 1}
    c.put(5, 50);                                     // evicts LRU key 1
    assert(c.get(1) == std::nullopt && c.get(5).value() == 50);
    assert(c.order() == std::vector<int>{5, 4, 3});
}

static void testUpdateExistingKey() {
    LruCache<int, std::string> c(2);
    c.put(1, "a"); c.put(2, "b");
    c.put(1, "A");                    // update, not a new entry
    assert(c.size() == 2 && c.order() == std::vector<int>{1, 2});
    assert(c.get(1).value() == "A" && c.get(2).value() == "b");  // now {2, 1}
    c.put(3, "c");                    // evicts LRU key 1
    assert(c.get(1) == std::nullopt && c.size() == 2);
    assert(c.get(2).value() == "b" && c.get(3).value() == "c");
}

static void testErase() {
    LruCache<int, int> c(3);
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    assert(c.erase(2) && !c.erase(2));        // hit, then idempotent miss
    assert(c.get(2) == std::nullopt && c.size() == 2);
    assert(c.order() == std::vector<int>{3, 1});
    assert(c.erase(3) && c.erase(1) && c.empty() && c.order().empty());
    c.put(7, 7);
    assert(c.get(7).value() == 7);
    c.clear();
    assert(c.empty() && c.size() == 0);
}

static void testCapacityOne() {
    LruCache<int, int> c(1);
    c.put(1, 1);
    c.put(2, 2);                  // evicts key 1 right away
    assert(c.size() == 1 && c.get(1) == std::nullopt && c.get(2).value() == 2);
    c.put(2, 22);                 // updating still fits
    assert(c.size() == 1 && c.get(2).value() == 22);
}

static void testConcurrentDisjointKeys() {
    constexpr int kThreads = 4, kKeys = 100, kRounds = 200;
    LruCache<int, int> c(kThreads * kKeys);  // 400 keys => nothing is evicted
    std::vector<std::thread> pool;
    for (int t = 0; t < kThreads; ++t)
        pool.emplace_back([&c, t, kKeys, kRounds] {
            for (int r = 0; r < kRounds; ++r)
                for (int i = 0; i < kKeys; ++i) {
                    const int key = t * kKeys + i;
                    c.put(key, r);
                    assert(c.get(key).value() == r);  // keys are thread-private
                }
        });
    for (auto& th : pool) th.join();
    assert(c.size() == kThreads * kKeys);
    for (int t = 0; t < kThreads; ++t)
        for (int i = 0; i < kKeys; ++i)
            assert(c.get(t * kKeys + i).value() == kRounds - 1);
}

static void testConcurrentMixedOps() {
    LruCache<int, int> c(64);
    std::vector<std::thread> pool;
    for (int t = 0; t < 4; ++t)
        pool.emplace_back([&c, t] {
            std::mt19937 rng(1234567u + t);
            for (int i = 0; i < 4000; ++i) {
                const int key = static_cast<int>(rng() % 256);
                if ((i & 3) == 0) c.put(key, key + t);
                else if ((i & 3) == 1) (void)c.get(key);
                else if ((i & 3) == 2) c.erase(key);
                else assert(c.size() <= c.capacity());
            }
        });
    for (auto& th : pool) th.join();
    assert(c.size() <= c.capacity());
    assert(c.order().size() == c.size());   // list and index agree
    for (int k : c.order()) assert(c.get(k).has_value());
}

int main() {
    testPutGetAndMiss(); testEvictionOrder(); testUpdateExistingKey();
    testErase(); testCapacityOne();
    testConcurrentDisjointKeys(); testConcurrentMixedOps();
    std::puts("All LruCache unit tests passed.");
    return 0;
}
