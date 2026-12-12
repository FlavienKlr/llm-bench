// Thread-safe LRU cache template (C++17) + unit tests using assert.
#include <cassert>
#include <atomic>
#include <cstddef>
#include <iostream>
#include <list>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename K, typename V>
class LRUCache {
public:
    using Entry = std::pair<K, V>;
    using List  = std::list<Entry>;

    explicit LRUCache(std::size_t capacity) : cap_(capacity) {}
    LRUCache(const LRUCache&) = delete;
    LRUCache& operator=(const LRUCache&) = delete;

    // Returns false if absent; marks the key most-recently-used on hit.
    bool get(const K& key, V& out) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.splice(list_.begin(), list_, it->second);  // iterator-stable O(1)
        out = it->second->second;
        return true;
    }

    // Insert or update; evicts least-recently-used entries when over capacity.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mtx_);
        if (cap_ == 0) return;
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        list_.emplace_front(key, value);
        map_.emplace(key, list_.begin());
        while (map_.size() > cap_) {
            map_.erase(list_.back().first);
            list_.pop_back();
        }
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const { std::lock_guard<std::mutex> l(mtx_); return map_.size(); }
    bool empty() const { return size() == 0; }
    std::size_t capacity() const { return cap_; }
    std::vector<K> lruToMru() const {                     // test/inspection helper
        std::lock_guard<std::mutex> lock(mtx_);
        std::vector<K> keys;
        keys.reserve(list_.size());
        for (const Entry& e : list_) keys.push_back(e.first);
        return keys;
    }

private:
    mutable std::mutex mtx_;
    List list_;                                            // front = most recent
    std::unordered_map<K, typename List::iterator> map_;
    const std::size_t cap_;
};

using IC = LRUCache<int, int>;
using SI = LRUCache<std::string, int>;

static void test_basic_get_put() {
    SI c(4);
    int v = -7;
    assert(!c.get("nope", v));
    assert(v == -7);                       // out param untouched on miss
    c.put("x", 42);
    assert(c.get("x", v) && v == 42);
    assert(c.size() == 1 && !c.empty() && c.capacity() == 4);
    c.get("x", v);
    assert(c.size() == 1);                 // get never inserts
}

static void test_eviction_order() {
    IC c(3);
    c.put(1, 10); c.put(2, 20); c.put(3, 30);
    assert(c.lruToMru() == std::vector<int>{1, 2, 3});
    int v;
    assert(c.get(1, v) && v == 10);        // 1 becomes MRU
    assert(c.lruToMru() == std::vector<int>{2, 3, 1});
    c.put(4, 40);                          // evicts LRU key 2
    assert(c.size() == 3 && !c.get(2, v));
    assert(c.lruToMru() == std::vector<int>{3, 1, 4});
    for (int i = 5; i <= 50; ++i) c.put(i, i);
    assert(c.size() == 3);                 // capacity always respected
    c.put(2, 200);                         // key can be re-added after eviction
    assert(c.get(2, v) && v == 200);
}

static void test_update_existing_key() {
    SI c(2);
    c.put("a", 1); c.put("b", 2);
    c.put("a", 11);                        // update: no growth, "a" -> MRU
    assert(c.size() == 2);
    int v;
    assert(c.get("a", v) && v == 11);
    assert(c.lruToMru() == std::vector<std::string>{"b", "a"});
    c.put("c", 3);                         // evicts "b", not "a"
    assert(!c.get("b", v) && c.get("a", v) && v == 11);
}

static void test_erase() {
    IC c(3);
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    int v;
    assert(c.erase(2) && c.size() == 2 && !c.get(2, v));
    assert(!c.erase(2));                   // erasing twice fails
    assert(c.lruToMru() == std::vector<int>{1, 3});
    c.put(2, 22);
    assert(c.get(2, v) && v == 22);
    assert(c.erase(1) && c.erase(3) && c.empty() && c.size() == 0);
}

static void test_capacity_edges() {
    IC zero(0);
    int v = 0;
    zero.put(1, 1);
    assert(zero.empty() && !zero.get(1, v) && !zero.erase(1));
    IC one(1);
    one.put(1, 1); one.put(2, 2); one.put(1, 100);
    assert(one.size() == 1 && one.get(1, v) && v == 100);
    one.put(1, 5);
    assert(one.size() == 1 && one.lruToMru() == std::vector<int>{1});
}

static void test_concurrent_4_threads() {
    const int kThreads = 4, kIters = 20000;
    IC cache(64);
    std::atomic<long> hits{0}, misses{0};
    std::vector<std::thread> threads;
    for (int t = 0; t < kThreads; ++t) {
        threads.emplace_back([&cache, &hits, &misses, t] {
            for (int i = 0; i < kIters; ++i) {
                int own = t * 100000 + i % 300;   // private key space
                cache.put(own, i);
                int v = -1;
                if (cache.get(own, v)) { assert(v == i); ++hits; } else ++misses;
                int probe = (t * 7919 + i) % 400000;  // shared key space
                int w = 0;
                if (cache.get(probe, w)) ++hits; else ++misses;
                if (i % 5 == 0) cache.erase(probe);
                cache.lruToMru();                  // concurrent read path
            }
        });
    }
    for (auto& th : threads) th.join();
    assert(cache.size() <= cache.capacity());
    assert(cache.lruToMru().size() == cache.size());   // list/map stay in sync
    assert(hits > 0 && misses > 0);
    int v;
    cache.put(999, 7);
    assert(cache.get(999, v) && v == 7);               // still usable
}

int main() {
    test_basic_get_put();
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_capacity_edges();
    test_concurrent_4_threads();
    std::cout << "all tests passed\n";
    return 0;
}
