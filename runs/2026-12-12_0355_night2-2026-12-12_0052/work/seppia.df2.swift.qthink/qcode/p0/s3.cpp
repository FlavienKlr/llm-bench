#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>
#include <iostream>

// Thread-safe LRU cache: fixed capacity, least-recently-used entry evicted on overflow.
template <typename K, typename V>
class LRUCache {
public:
    using List = std::list<std::pair<K, V>>;  // front == most recently used

    explicit LRUCache(std::size_t capacity) : cap_(capacity) {}

    LRUCache(const LRUCache&) = delete;
    LRUCache& operator=(const LRUCache&) = delete;

    bool get(const K& key, V& out) {
        std::lock_guard<std::mutex> lk(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.splice(items_.begin(), items_, it->second);  // promote, iterators stay valid
        out = it->second->second;
        return true;
    }

    void put(const K& key, const V& value) {
        if (cap_ == 0) return;
        std::lock_guard<std::mutex> lk(mtx_);
        auto it = map_.find(key);
        if (it != map_.end()) {                 // update existing key, refresh recency
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        if (items_.size() >= cap_) {            // evict least recently used
            map_.erase(items_.back().first);
            items_.pop_back();
        }
        items_.emplace_front(key, value);
        map_.emplace(key, items_.begin());
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lk(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lk(mtx_);
        return items_.size();
    }
    std::size_t capacity() const { return cap_; }

    // Test helper: keys ordered most-recently-used first.
    std::vector<K> order() const {
        std::lock_guard<std::mutex> lk(mtx_);
        std::vector<K> out;
        out.reserve(items_.size());
        for (const auto& kv : items_) out.push_back(kv.first);
        return out;
    }

private:
    std::size_t cap_;
    mutable std::mutex mtx_;
    List items_;
    std::unordered_map<K, typename List::iterator> map_;
};

int main() {
    // 1) Eviction order: "get" refreshes recency, so "b" is the victim.
    {
        LRUCache<int, int> c(3);
        c.put(1, 10); c.put(2, 20); c.put(3, 30);
        int v = 0;
        assert(c.get(1, v) && v == 10);          // 1 becomes most recent
        c.put(4, 40);                             // evicts least recent: 2
        assert(c.size() == 3);
        assert((c.order() == std::vector<int>{4, 1, 3}));
        assert(!c.get(2, v));
        c.put(5, 50); c.put(6, 60); c.put(7, 70);  // repeated overflow keeps size fixed
        assert(c.size() == 3);
    }

    // 2) Updating an existing key overwrites value and refreshes position.
    {
        LRUCache<std::string, int> c(2);
        c.put("a", 1); c.put("b", 2);
        c.put("a", 100);
        assert(c.size() == 2);
        int v = 0;
        assert(c.get("a", v) && v == 100);
        c.put("c", 3);                            // "a" was refreshed -> "b" evicted
        assert(c.get("b", v) == false);
        assert(c.get("a", v) && c.get("c", v));
        assert(c.size() == 2 && c.capacity() == 2);
    }

    // 3) Erase.
    {
        LRUCache<int, int> c(3);
        c.put(1, 1); c.put(2, 2); c.put(3, 3);
        assert(c.erase(2));
        assert(!c.erase(2));                      // idempotent / missing key
        int v = 0;
        assert(!c.get(2, v) && c.get(1, v) && c.get(3, v));
        assert(c.size() == 2 && c.order() == std::vector<int>{3, 1});
        c.put(2, 22);                             // re-insert after erase works
        assert(c.get(2, v) && v == 22);
    }

    // 4) Zero-capacity cache accepts nothing.
    {
        LRUCache<int, int> c(0);
        c.put(1, 1);
        int v = 0;
        assert(c.size() == 0 && !c.get(1, v));
    }

    // 5) Concurrent access, phase A: 4 threads, disjoint key ranges, no eviction.
    {
        const int T = 4, N = 500;
        LRUCache<int, int> c(static_cast<std::size_t>(T) * N);
        std::vector<std::thread> ts;
        for (int t = 0; t < T; ++t) {
            ts.emplace_back([&c, t, N] {
                for (int i = 0; i < N; ++i) c.put(t * N + i, t * 1000 + i);
                int v = 0;
                for (int i = 0; i < N; ++i) {
                    assert(c.get(t * N + i, v));
                    assert(v == t * 1000 + i);
                }
            });
        }
        for (auto& th : ts) th.join();
        assert(c.size() == static_cast<std::size_t>(T) * N);
    }

    // 6) Concurrent access, phase B: 4 threads hammering a shared, over-subscribed
    //    key space with puts, gets and erases; only invariants are checked.
    {
        LRUCache<int, std::string> c(64);
        std::vector<std::thread> ts;
        for (int t = 0; t < 4; ++t) {
            ts.emplace_back([&c, t] {
                for (int i = 0; i < 5000; ++i) {
                    int key = (t * 7919 + i * 31) % 500;
                    switch (i % 3) {
                        case 0: c.put(key, "v" + std::to_string(i)); break;
                        case 1: { std::string v; c.get(key, v); } break;
                        default: c.erase(key); break;
                    }
                    assert(c.size() <= 64);
                }
            });
        }
        for (auto& th : ts) th.join();
        assert(c.size() <= 64);
        int v = 0;
        assert(!c.get(0, v));                     // sanity: cache still functional
        c.put(9999, "final");
        assert(c.get(9999, v) && c.size() >= 1);
    }

    std::cout << "all tests passed\n";
    return 0;
}
