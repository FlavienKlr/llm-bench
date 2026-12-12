#include <algorithm>
#include <atomic>
#include <cassert>
#include <cstddef>
#include <iostream>
#include <list>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Thread-safe Least-Recently-Used cache. Front of the list is the most
// recently used entry; the back is the first candidate for eviction.
template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity = 1)
        : cap_(capacity == 0 ? 1 : capacity) {}

    bool get(const K& key, V& out) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        items_.splice(items_.begin(), items_, it->second);  // refresh recency
        out = it->second->second;
        return true;
    }

    // Inserts or updates; evicts the least recently used entry if full.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mtx_);
        if (auto it = index_.find(key); it != index_.end()) {
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        if (items_.size() >= cap_) {
            index_.erase(items_.back().first);
            items_.pop_back();
        }
        items_.emplace_front(key, value);
        index_.emplace(key, items_.begin());
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        items_.erase(it->second);
        index_.erase(it);
        return true;
    }

    bool contains(const K& key) {  // does not change recency
        std::lock_guard<std::mutex> lock(mtx_);
        return index_.find(key) != index_.end();
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mtx_);
        return index_.size();
    }

    std::size_t capacity() const { return cap_; }

    std::vector<K> recencyOrder() const {  // front == most recently used
        std::lock_guard<std::mutex> lock(mtx_);
        std::vector<K> out;
        out.reserve(items_.size());
        for (const auto& kv : items_) out.push_back(kv.first);
        return out;
    }

private:
    mutable std::mutex mtx_;
    std::size_t cap_;
    std::list<std::pair<K, V>> items_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> index_;
};

void testEvictionOrder() {
    LRUCache<int, std::string> c(3);
    std::string v;
    c.put(1, "a"); c.put(2, "b"); c.put(3, "c");
    assert(c.recencyOrder() == std::vector<int>({3, 2, 1}));
    assert(c.get(1, v) && v == "a");                      // 1 becomes most recent
    assert(c.recencyOrder() == std::vector<int>({1, 3, 2}));
    c.put(4, "d");                                        // evicts 2 (least recent)
    assert(!c.contains(2) && c.size() == 3);
    assert(c.recencyOrder() == std::vector<int>({4, 1, 3}));
    c.put(5, "e");                                        // evicts 3
    assert(!c.contains(3) && c.contains(1) && c.contains(4) && c.contains(5));
    assert(c.size() == 3 && c.capacity() == 3);
    v.clear();
    assert(!c.get(99, v) && v.empty());                   // missing key, out untouched
}

void testUpdateExistingKey() {
    LRUCache<int, int> c(3);
    int v = 0;
    c.put(1, 10); c.put(2, 20); c.put(3, 30);
    c.put(1, 11);                                        // update: no growth, recency bump
    assert(c.size() == 3 && c.recencyOrder() == std::vector<int>({1, 3, 2}));
    assert(c.get(1, v) && v == 11);
    c.put(4, 40);                                        // must evict 2, not 1
    assert(!c.contains(2) && c.get(1, v) && v == 11);
    assert(c.recencyOrder() == std::vector<int>({4, 1, 3}));
    LRUCache<int, int> one(0);                           // capacity clamped to 1
    one.put(1, 1); one.put(2, 2);
    assert(one.size() == 1 && !one.contains(1) && one.contains(2));
}

void testErase() {
    LRUCache<int, int> c(3);
    assert(!c.erase(7));
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    assert(c.erase(2) && !c.contains(2) && c.size() == 2);
    c.put(4, 4);                                          // room for one more
    assert(c.size() == 3 && c.contains(1) && c.contains(3) && c.contains(4));
    c.put(5, 5);                                          // evicts least recent (1)
    assert(!c.contains(1) && c.size() == 3);
    assert(!c.erase(1));
    c.put(1, 1);
    assert(c.erase(1) && c.size() == 3);
}

void testConcurrentAccess() {
    for (std::size_t cap : {std::size_t(64), std::size_t(1)}) {
        const int kIterations = 20000;
        LRUCache<int, long long> cache(cap);
        std::atomic<bool> bad{false};
        std::vector<std::thread> threads;
        for (int t = 0; t < 4; ++t) {
            threads.emplace_back([&cache, &bad, t, cap, kIterations] {
                for (int i = 0; i < kIterations; ++i) {
                    int key = t * 1000 + (i % 200);
                    long long expect = static_cast<long long>(key) * 1000;
                    cache.put(key, expect);
                    long long got = 0;
                    if (cache.get(key, got) && got != expect) bad = true;
                    cache.contains(key);
                    if (i % 3 == 0) cache.erase(key);
                    if (cache.size() > cache.capacity()) bad = true;
                }
            });
        }
        for (auto& th : threads) th.join();
        assert(!bad.load());
        assert(cache.size() <= cache.capacity());
    }
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrentAccess();
    std::cout << "all tests passed\n";
    return 0;
}
