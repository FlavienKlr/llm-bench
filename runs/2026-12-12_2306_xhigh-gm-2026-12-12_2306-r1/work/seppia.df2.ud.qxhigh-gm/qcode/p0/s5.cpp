#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Thread-safe LRU cache: front of list = most recently used, back = least recently used.
template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    bool get(const K& key, V* out) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.splice(list_.begin(), list_, it->second);  // mark as MRU
        *out = it->second->second;
        return true;
    }

    void put(const K& key, const V& value) {
        if (capacity_ == 0) return;
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {  // update existing key + refresh recency
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        if (list_.size() >= capacity_) {  // evict LRU
            map_.erase(list_.back().first);
            list_.pop_back();
        }
        list_.emplace_front(key, value);
        map_.emplace(key, list_.begin());
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.size();
    }

    std::size_t capacity() const { return capacity_; }

    // Keys ordered most- to least-recently used (for tests).
    std::vector<K> keysMRUToFront() const {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<K> keys;
        keys.reserve(list_.size());
        for (const auto& kv : list_) keys.push_back(kv.first);
        return keys;
    }

private:
    using Entry = std::pair<K, V>;
    using ListIt = typename std::list<Entry>::iterator;
    std::size_t capacity_;
    mutable std::mutex mutex_;
    std::list<Entry> list_;
    std::unordered_map<K, ListIt> map_;
};

static void testEvictionOrder() {
    LRUCache<int, std::string> c(3);
    c.put(1, "one");
    c.put(2, "two");
    c.put(3, "three");
    std::string v;
    assert(c.get(1, &v) && v == "one");  // 1 becomes MRU, so 2 is now LRU
    c.put(4, "four");                     // evicts 2
    assert(!c.get(2, &v));
    assert(c.get(1, &v) && v == "one");
    assert(c.get(3, &v) && v == "three");
    assert(c.get(4, &v) && v == "four");
    assert(c.size() == 3);
    assert(c.keysMRUToFront() == std::vector<int>{4, 3, 1});
}

static void testUpdateExistingKey() {
    LRUCache<int, int> c(2);
    c.put(1, 100);
    c.put(2, 200);
    c.put(1, 111);  // update in place; 1 becomes MRU
    assert(c.size() == 2);
    int v = 0;
    assert(c.get(1, &v) && v == 111);
    c.put(3, 300);  // 2 is now the LRU victim
    assert(!c.get(2, &v));
    assert(c.get(1, &v) && v == 111);
    assert(c.get(3, &v) && v == 300);
    assert(c.size() == 2);
}

static void testErase() {
    LRUCache<std::string, int> c(3);
    c.put("a", 1);
    c.put("b", 2);
    c.put("c", 3);
    assert(c.size() == 3);
    assert(c.erase("b"));
    assert(!c.erase("b"));
    assert(!c.erase("zzz"));
    int v = 0;
    assert(!c.get("b", &v));
    assert(c.get("a", &v) && v == 1);
    assert(c.get("c", &v) && v == 3);
    assert(c.size() == 2);
    c.put("b", 22);
    assert(c.get("b", &v) && v == 22);
    assert(c.size() == 3);
}

static void testCapacityEdge() {
    LRUCache<int, int> c0(0);
    c0.put(1, 1);
    assert(c0.size() == 0);
    int v;
    assert(!c0.get(1, &v));
    LRUCache<int, int> c1(1);
    c1.put(1, 1);
    c1.put(2, 2);
    assert(c1.size() == 1 && !c1.get(1, &v) && c1.get(2, &v));
}

static void testConcurrentAccess() {
    const int kThreads = 4;
    const int kOps = 2000;
    LRUCache<int, int> cache(64);
    std::vector<std::thread> threads;
    threads.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t) {
        threads.emplace_back([&cache, t]() {
            for (int i = 0; i < kOps; ++i) {
                const int key = t * kOps + i;  // globally unique per thread
                cache.put(key, key * 2);
                int v = 0;
                assert(cache.get(key, &v) && v == key * 2);
                if (i % 3 == 0) {              // extra unsanctioned reads
                    int x = 0;
                    cache.get(t * kOps, &x);
                }
                if (i % 5 == 0) cache.erase(key);
            }
        });
    }
    for (auto& th : threads) th.join();
    assert(cache.size() <= cache.capacity());
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testCapacityEdge();
    testConcurrentAccess();
    return 0;
}
