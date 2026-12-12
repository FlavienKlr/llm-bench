#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : cap_(capacity) {
        assert(capacity > 0);
    }

    // Copies value for `key` into `out`; returns true if found and refreshes recency.
    bool get(const K& key, V& out) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.splice(list_.begin(), list_, it->second);
        out = it->second->second;
        return true;
    }

    // Inserts or updates; evicts least recently used entry when over capacity.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lk(mu_);
        if (auto it = map_.find(key); it != map_.end()) {
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        if (map_.size() >= cap_) {
            map_.erase(list_.back().first);
            list_.pop_back();
        }
        list_.emplace_front(key, value);
        map_[key] = list_.begin();
    }

    // Returns true if `key` was present and removed.
    bool erase(const K& key) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lk(mu_);
        return map_.size();
    }

private:
    using ListIt = typename std::list<std::pair<K, V>>::iterator;
    std::size_t cap_;
    std::list<std::pair<K, V>> list_;  // front = most recently used
    std::unordered_map<K, ListIt> map_;
    mutable std::mutex mu_;
};

static void testEvictionOrder() {
    LRUCache<int, int> c(3);
    int v;
    c.put(1, 10); c.put(2, 20); c.put(3, 30);
    assert(c.get(1, v) && v == 10);  // 1 becomes most recent
    c.put(4, 40);                    // evicts least recent: 2
    assert(!c.get(2, v));
    assert(c.get(1, v) && v == 10);
    assert(c.get(3, v) && v == 30);
    assert(c.get(4, v) && v == 40);
    assert(c.size() == 3);
    c.put(5, 50);                    // now 3 is least recent -> evicted
    assert(!c.get(3, v));
    assert(c.size() == 3);
}

static void testUpdateExistingKey() {
    LRUCache<int, int> c(2);
    int v;
    c.put(1, 1);
    c.put(2, 2);
    c.put(1, 100);  // update: size unchanged, recency refreshed
    assert(c.size() == 2);
    assert(c.get(1, v) && v == 100);
    c.put(3, 3);    // key 2 is now least recent -> evicted
    assert(!c.get(2, v));
    assert(c.get(1, v) && v == 100);
    assert(c.get(3, v) && v == 3);
    assert(c.size() == 2);
}

static void testErase() {
    LRUCache<int, int> c(2);
    int v;
    assert(!c.erase(42));
    c.put(1, 1); c.put(2, 2);
    assert(c.erase(1));
    assert(!c.get(1, v));
    assert(!c.erase(1));
    assert(c.size() == 1);
    c.put(3, 3);   // size 2, no eviction
    assert(c.get(2, v) && v == 2);
    c.put(4, 4);   // key 2 becomes least recent -> evicted
    assert(!c.get(2, v));
    assert(c.get(4, v) && v == 4);
    assert(c.get(3, v) && v == 3);
}

static void testConcurrentAccess() {
    constexpr int kThreads = 4, kOps = 2000, kKeys = 300;
    LRUCache<int, int> c(50);
    std::vector<std::thread> threads;
    threads.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t) {
        threads.emplace_back([&c, t]() {
            const int base = t * 100000;  // disjoint key spaces, shared cache
            for (int i = 0; i < kOps; ++i) {
                const int key = base + (i % kKeys);
                int out = 0;
                switch (i % 3) {
                    case 0: c.get(key, out); break;
                    case 1: c.put(key, i); break;
                    default: c.erase(key); break;
                }
            }
        });
    }
    for (auto& th : threads) th.join();
    assert(c.size() <= 50);  // capacity invariant holds
    int v;
    c.put(999999, 7);
    assert(c.get(999999, v) && v == 7);
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrentAccess();
    return 0;
}
