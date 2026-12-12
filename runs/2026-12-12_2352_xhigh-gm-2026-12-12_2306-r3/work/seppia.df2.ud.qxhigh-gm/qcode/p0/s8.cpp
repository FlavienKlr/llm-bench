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
    explicit LRUCache(std::size_t cap) : cap_(cap) {}

    bool get(const K& key, V& out) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.splice(items_.begin(), items_, it->second); // mark most-recent
        out = it->second->second;
        return true;
    }

    void put(const K& key, const V& val) {
        std::lock_guard<std::mutex> lock(mu_);
        if (cap_ == 0) return;
        auto it = map_.find(key);
        if (it != map_.end()) {                 // existing key: update + refresh
            it->second->second = val;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        if (items_.size() >= cap_) {            // evict least-recently-used (tail)
            map_.erase(items_.back().first);
            items_.pop_back();
        }
        items_.emplace_front(key, val);
        map_.emplace(key, items_.begin());
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second);
        map_.erase(it);
        return true;
    }

    bool contains(const K& k) { V v; return get(k, v); }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mu_);
        return items_.size();
    }

private:
    using List = std::list<std::pair<K, V>>;   // front = MRU, back = LRU
    std::size_t cap_;
    List items_;
    std::unordered_map<K, typename List::iterator> map_;
    mutable std::mutex mu_;
};

int main() {
    // Test 1: eviction order (least-recently-used entry is evicted)
    {
        LRUCache<int, int> c(3);
        c.put(1, 10); c.put(2, 20); c.put(3, 30);
        int v;
        assert(c.get(1, v) && v == 10);        // 1 becomes most-recent
        c.put(4, 40);                          // evicts 2
        assert(c.size() == 3);
        assert(!c.contains(2));
        assert(c.contains(1) && c.contains(3) && c.contains(4));
        c.put(5, 50);                          // 3 is now LRU -> evicted
        assert(!c.contains(3));
        assert(c.contains(1) && c.contains(4) && c.contains(5));
    }

    // Test 2: updating an existing key refreshes recency, keeps size
    {
        LRUCache<int, int> c(2);
        c.put(1, 10); c.put(2, 20);
        c.put(1, 99);
        int v;
        assert(c.get(1, v) && v == 99);
        assert(c.size() == 2);
        c.put(3, 30);                          // evicts 2, not 1
        assert(!c.contains(2) && c.contains(1) && c.contains(3));
    }

    // Test 3: erase
    {
        LRUCache<int, int> c(2);
        c.put(1, 10); c.put(2, 20);
        assert(c.erase(2));
        assert(!c.erase(2));                   // double erase -> false
        assert(!c.erase(42));                  // missing key  -> false
        assert(!c.contains(2));
        c.put(3, 30);                          // room freed: no eviction needed
        assert(c.size() == 2 && c.contains(1) && c.contains(3));
        c.put(2, 22);                          // re-inserting evicted key works
        int v;
        assert(c.get(2, v) && v == 22);
    }

    // Test 4: concurrent access from 4 std::threads
    {
        const std::size_t cap = 50;
        LRUCache<int, int> c(cap);
        std::vector<std::thread> threads;
        for (int t = 0; t < 4; ++t) {
            threads.emplace_back([&c] {
                for (int i = 0; i < 20000; ++i) {
                    int key = i % 200;         // shared keys -> real contention
                    c.put(key, i);
                    int v;
                    c.get(key, v);
                    if (i % 7 == 0) c.erase(key);
                    c.contains(key);
                }
            });
        }
        for (auto& th : threads) th.join();
        assert(c.size() <= cap);               // capacity holds under races
        int v;
        c.put(1, 1);
        assert(c.get(1, v) && v == 1);         // cache still functional
    }
    return 0;
}
