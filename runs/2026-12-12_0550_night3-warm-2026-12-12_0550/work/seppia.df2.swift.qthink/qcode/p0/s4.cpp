#include <cassert>
#include <cstddef>
#include <iostream>
#include <list>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Thread-safe LRU cache. Front of list_ = most recently used, back = eviction candidate.
template <typename K, typename V>
class LRUCache {
public:
    using ListType = std::list<std::pair<K, V>>;
    using MapType  = std::unordered_map<K, typename ListType::iterator>;

    explicit LRUCache(std::size_t capacity) : cap_(capacity) {}

    bool get(const K& key, V& out) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.splice(list_.begin(), list_, it->second);   // mark as MRU
        out = it->second->second;
        return true;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {                           // update + promote
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        list_.emplace_front(key, value);
        map_[key] = list_.begin();
        while (list_.size() > cap_) {                     // evict LRU (handles cap_ == 0)
            map_.erase(list_.back().first);
            list_.pop_back();
        }
    }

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
        return list_.size();
    }
    std::size_t capacity() const { return cap_; }

    // Introspection helper for tests: keys ordered MRU -> LRU.
    std::vector<K> keysMRUtoLRU() const {
        std::lock_guard<std::mutex> lk(mu_);
        std::vector<K> out;
        out.reserve(list_.size());
        for (const auto& kv : list_) out.push_back(kv.first);
        return out;
    }

private:
    mutable std::mutex mu_;
    std::size_t cap_;
    ListType list_;
    MapType  map_;
};

template <typename C>
static bool has(const C& c, int k) { int v = -1; return c.get(k, v); }

int main() {
    // Eviction order respects recency.
    {
        LRUCache<int, int> c(3);
        c.put(1, 10); c.put(2, 20); c.put(3, 30);
        int v = 0;
        assert(c.get(1, v) && v == 10);          // 1 becomes MRU
        c.put(4, 40);                            // evicts 2 (LRU)
        assert(c.keysMRUtoLRU() == std::vector<int>{4, 1, 3});
        assert(c.size() == 3 && c.capacity() == 3);
        assert(!has(c, 2));
        assert(c.get(3, v) && v == 30);
        assert(c.keysMRUtoLRU() == std::vector<int>{3, 4, 1});
    }
    // Updating an existing key overwrites and refreshes recency.
    {
        LRUCache<int, int> c(2);
        c.put(1, 100); c.put(2, 200);
        c.put(1, 111);
        int v = 0;
        assert(c.get(1, v) && v == 111);
        assert(c.size() == 2);
        c.put(3, 300);                           // evicts 2
        assert(!has(c, 2) && c.get(1, v) && v == 111);
    }
    // Erase removes and frees capacity.
    {
        LRUCache<int, int> c(3);
        c.put(1, 1); c.put(2, 2); c.put(3, 3);
        assert(c.erase(2) && !c.erase(2) && c.size() == 2);
        c.put(4, 4);                             // evicts 1
        assert(!has(c, 1) && has(c, 4) && has(c, 3) && c.size() == 3);
    }
    // Degenerate capacity.
    {
        LRUCache<int, int> c(0);
        c.put(1, 1);
        assert(c.size() == 0 && !has(c, 1));
    }
    // Concurrent access from 4 threads over disjoint key ranges.
    {
        LRUCache<int, int> c(500);
        std::vector<std::thread> ts;
        for (int t = 0; t < 4; ++t) {
            ts.emplace_back([&c, t] {
                for (int j = 0; j < 100; ++j) c.put(t * 100 + j, j * 7);
                for (int j = 0; j < 100; ++j) {
                    int v = -1;
                    assert(c.get(t * 100 + j, v) && v == j * 7);
                }
                for (int j = 0; j < 50; ++j) assert(c.erase(t * 100 + j));
                for (int j = 0; j < 50; ++j) assert(!has(c, t * 100 + j));
                for (int j = 50; j < 100; ++j) assert(has(c, t * 100 + j));
            });
        }
        for (auto& th : ts) th.join();
        assert(c.size() == 200 && c.size() <= c.capacity());
    }
    std::cout << "all tests passed\n";
    return 0;
}
