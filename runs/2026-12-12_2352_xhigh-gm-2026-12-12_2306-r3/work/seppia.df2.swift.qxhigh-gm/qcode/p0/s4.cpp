// Thread-safe LRU cache template (C++17) with unit tests.
#include <cassert>
#include <atomic>
#include <cstddef>
#include <list>
#include <mutex>
#include <random>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename K, typename V>
class LRUCache {
public:
    using List = std::list<std::pair<K, V>>;

    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    // Returns true if key was found; out receives the value and recency is refreshed.
    bool get(const K& key, V& out) {
        std::lock_guard<std::mutex> lock(mx_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.splice(list_.begin(), list_, it->second);  // move to MRU
        out = it->second->second;
        return true;
    }

    // Inserts or updates; evicts the least recently used entry when over capacity.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mx_);
        if (capacity_ == 0) return;
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        if (map_.size() >= capacity_) {
            map_.erase(list_.back().first);
            list_.pop_back();
        }
        list_.emplace_front(key, value);
        map_.emplace(key, list_.begin());
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mx_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mx_);
        return map_.size();
    }

    // Keys ordered most-recently-used first (order() [size()-1] is the next to evict).
    std::vector<K> order() const {
        std::lock_guard<std::mutex> lock(mx_);
        std::vector<K> out;
        out.reserve(list_.size());
        for (const auto& kv : list_) out.push_back(kv.first);
        return out;
    }

private:
    mutable std::mutex mx_;
    const std::size_t capacity_;
    List list_;
    std::unordered_map<K, typename List::iterator> map_;
};

static void testEvictionOrder() {
    LRUCache<int, int> c(3);
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    assert(c.order() == std::vector<int>({3, 2, 1}));
    int v = 0;
    assert(c.get(1, v) && v == 1);                 // 1 becomes MRU: 1,3,2
    assert(c.order() == std::vector<int>({1, 3, 2}));
    c.put(4, 4);                                   // evicts 2 (LRU)
    assert(c.size() == 3 && !c.get(2, v));
    assert(c.order() == std::vector<int>({4, 1, 3}));
    c.put(5, 5);                                   // evicts 3
    assert(!c.get(3, v) && c.get(5, v) && v == 5 && c.get(4, v) && v == 4);
}

static void testUpdateExistingKey() {
    LRUCache<int, std::string> c(2);
    c.put(1, "one"); c.put(2, "two");
    std::string s;
    assert(c.get(1, s) && s == "one");
    c.put(1, "ONE");                               // update: no eviction
    assert(c.size() == 2 && c.order() == std::vector<int>({1, 2}));
    assert(c.get(1, s) && s == "ONE" && c.get(2, s) && s == "two");
    c.put(3, "three");                             // now evicts 2
    assert(!c.get(2, s) && c.size() == 2);
}

static void testErase() {
    LRUCache<int, int> c(3);
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    int v = 0;
    assert(c.erase(2) && !c.get(2, v) && c.size() == 2);
    assert(!c.erase(2));                           // double erase fails
    assert(c.order() == std::vector<int>({3, 1}));
    c.put(4, 4);                                   // room left -> no eviction
    assert(c.size() == 3 && c.order() == std::vector<int>({4, 3, 1}));
    assert(c.erase(4) && c.erase(3) && c.erase(1) && c.size() == 0);
    c.put(7, 7);
    assert(c.get(7, v) && v == 7);
    LRUCache<int, int> zero(0);
    zero.put(1, 1);
    assert(zero.size() == 0 && !zero.get(1, v) && zero.order().empty());
}

static void testConcurrent() {
    const std::size_t kCapacity = 64, kKeys = 300, kOps = 3000;
    LRUCache<int, int> c(kCapacity);
    for (std::size_t i = 0; i < kCapacity; ++i) c.put(static_cast<int>(i), 0);
    std::atomic<int> hits{0};
    std::vector<std::thread> pool;
    for (int t = 0; t < 4; ++t) {
        pool.emplace_back([&c, &hits, t] {
            std::mt19937 rng(1000 + t);
            for (std::size_t i = 0; i < kOps; ++i) {
                int k = static_cast<int>(rng() % kKeys);
                if (i % 3 == 0) {
                    int v = 0;
                    if (c.get(k, v)) hits.fetch_add(1, std::memory_order_relaxed);
                    assert(v == k);                // stored value always encodes its key
                } else if (i % 3 == 1) {
                    c.put(k, k);
                } else {
                    c.erase(k);
                }
            }
        });
    }
    for (auto& th : pool) th.join();
    assert(c.size() <= kCapacity && c.size() > 0 && hits.load() > 0);
    std::vector<int> seen;
    int v = 0;
    for (int k : c.order()) {
        assert(c.get(k, v) && v == k);
        seen.push_back(k);
    }
    assert(seen.size() == c.size());
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrent();
    return 0;
}
