// Thread-safe LRU cache template (C++17). Self-contained, with assert-based tests.
#include <cassert>
#include <cstddef>
#include <list>
#include <shared_mutex>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <class K, class V>
class LRUCache {
public:
    using Iter = typename std::list<std::pair<K, V>>::iterator;

    explicit LRUCache(std::size_t capacity) : cap_(capacity) {}

    // Insert or update k->v; evict the least recently used entry when full.
    void put(const K& k, const V& v) {
        std::unique_lock<std::shared_mutex> lk(m_);
        if (cap_ == 0) return;  // zero capacity disables the cache
        auto it = idx_.find(k);
        if (it != idx_.end()) {  // update in place, then promote
            it->second->second = v;
            lst_.splice(lst_.begin(), lst_, it->second);
            return;
        }
        while (lst_.size() >= cap_) {  // list back == least recently used
            idx_.erase(lst_.back().first);
            lst_.pop_back();
        }
        lst_.emplace_front(k, v);
        idx_.emplace(k, lst_.begin());
    }

    // Returns false on miss. A hit promotes k to most recently used.
    bool get(const K& k, V& out) {
        std::unique_lock<std::shared_mutex> lk(m_);  // promotion mutates the list
        auto it = idx_.find(k);
        if (it == idx_.end()) return false;
        out = it->second->second;
        lst_.splice(lst_.begin(), lst_, it->second);
        return true;
    }

    bool contains(const K& k) const {  // read-only path
        std::shared_lock<std::shared_mutex> lk(m_);
        return idx_.find(k) != idx_.end();
    }

    bool erase(const K& k) {
        std::unique_lock<std::shared_mutex> lk(m_);
        auto it = idx_.find(k);
        if (it == idx_.end()) return false;
        lst_.erase(it->second);
        idx_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lk(m_);
        return idx_.size();
    }

    std::vector<K> recency() const {  // most-recently-used first; test helper
        std::shared_lock<std::shared_mutex> lk(m_);
        std::vector<K> out;
        out.reserve(lst_.size());
        for (const auto& kv : lst_) out.push_back(kv.first);
        return out;
    }

private:
    mutable std::shared_mutex m_;
    std::size_t cap_;
    std::list<std::pair<K, V>> lst_;  // front = most recently used
    std::unordered_map<K, Iter> idx_;
};

static void testEvictionOrder() {
    LRUCache<int, int> c(3);
    int v = 0;
    assert(c.size() == 0);
    assert(!c.get(1, v));
    c.put(1, 10);
    c.put(2, 20);
    c.put(3, 30);
    assert(c.size() == 3);
    assert(c.get(1, v) && v == 10);           // 1 promoted, so 2 is now LRU
    c.put(4, 40);
    const std::vector<int> mru_first{4, 1, 3};
    assert(c.recency() == mru_first);         // 2 evicted
    assert(!c.get(2, v));
    assert(c.get(3, v) && v == 30);
    LRUCache<int, int> one(1);
    one.put(1, 1);
    one.put(2, 2);
    assert(one.size() == 1 && !one.get(1, v) && one.get(2, v) && v == 2);
    LRUCache<int, int> zero(0);
    zero.put(1, 1);
    assert(zero.size() == 0 && !zero.get(1, v));
}

static void testUpdateExistingKey() {
    LRUCache<int, int> c(3);
    int v = 0;
    c.put(1, 1);
    c.put(2, 2);
    c.put(1, 99);  // must not grow the cache nor change recency of others
    assert(c.size() == 2);
    assert(c.get(1, v) && v == 99);
    assert(c.recency() == std::vector<int>({1, 2}));
    c.put(3, 3);
    c.put(2, 22);
    assert(c.size() == 3 && c.get(2, v) && v == 22);
}

static void testErase() {
    LRUCache<int, int> c(3);
    int v = 0;
    c.put(1, 1);
    c.put(2, 2);
    c.put(3, 3);
    assert(c.erase(2) && !c.erase(2) && !c.erase(99));
    assert(c.size() == 2 && !c.contains(2));
    assert(c.recency() == std::vector<int>({3, 1}));
    c.put(4, 4);  // 1 is now LRU
    assert(c.size() == 3 && !c.get(1, v) && c.get(4, v) && v == 4);
}

static void testConcurrent() {
    LRUCache<int, int> mixed(64);  // overlapping keys, heavy erase traffic
    auto worker = [&mixed](int id) {
        int v = 0;
        for (int i = 0; i < 20000; ++i) {
            const int key = (id * 7919 + i * 31) % 200;
            switch (i % 5) {
                case 0: mixed.put(key, key * 100 + id); break;
                case 1: (void)mixed.get(key, v); break;
                case 2: (void)mixed.erase(key); break;
                case 3: (void)mixed.contains(key); break;
                default: assert(mixed.size() <= 64); break;
            }
        }
    };
    std::thread t1(worker, 0), t2(worker, 1), t3(worker, 2), t4(worker, 3);
    t1.join(); t2.join(); t3.join(); t4.join();
    assert(mixed.size() <= 64);

    LRUCache<int, int> disjoint(4 * 250);  // disjoint key ranges: no eviction
    auto writer = [&disjoint](int id) {
        for (int k = 0; k < 250; ++k) disjoint.put(id * 1000 + k, id * 100000 + k);
    };
    std::thread w1(writer, 0), w2(writer, 1), w3(writer, 2), w4(writer, 3);
    w1.join(); w2.join(); w3.join(); w4.join();
    int v = 0;
    for (int id = 0; id < 4; ++id)
        for (int k = 0; k < 250; ++k)
            assert(disjoint.get(id * 1000 + k, v) && v == id * 100000 + k);
    assert(disjoint.size() == 1000);
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrent();
    return 0;
}
