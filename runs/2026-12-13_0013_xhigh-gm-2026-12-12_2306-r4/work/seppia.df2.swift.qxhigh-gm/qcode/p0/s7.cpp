#include <cassert>
#include <cstddef>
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
    explicit LRUCache(std::size_t capacity) : cap_(capacity) {}

    bool get(const K& key, V& out) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.splice(list_.begin(), list_, it->second);  // hit -> MRU
        out = it->second->second;
        return true;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {                          // update + MRU
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        list_.emplace_front(key, value);
        map_[key] = list_.begin();
        while (map_.size() > cap_) {                     // evict LRU (back)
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

    std::size_t size() const { std::lock_guard<std::mutex> lk(mu_); return map_.size(); }
    bool empty() const { return size() == 0; }

    std::vector<K> keysLRUToMRU() const {                // for test assertions
        std::lock_guard<std::mutex> lk(mu_);
        std::vector<K> keys;
        for (auto r = list_.rbegin(); r != list_.rend(); ++r) keys.push_back(r->first);
        return keys;
    }

private:
    using Entry = std::pair<K, V>;
    using ListIt = typename std::list<Entry>::iterator;
    std::size_t cap_;
    std::list<Entry> list_;                             // front = MRU, back = LRU
    std::unordered_map<K, ListIt> map_;
    mutable std::mutex mu_;
};

int main() {
    // Eviction order: get() marks key as MRU, so the LRU key is evicted next.
    {
        LRUCache<int, int> c(3);
        c.put(1, 10); c.put(2, 20); c.put(3, 30);
        int v = 0;
        assert(c.get(1, v) && v == 10);                 // order LRU..MRU: 2,3,1
        c.put(4, 40);                                   // evicts 2
        assert(c.size() == 3 && !c.get(2, v));
        assert((c.keysLRUToMRU() == std::vector<int>{3, 1, 4}));
    }

    // Updating an existing key changes the value, keeps size, refreshes recency.
    {
        LRUCache<std::string, int> c(2);
        c.put("a", 1); c.put("b", 2);
        c.put("a", 11);                                 // update, a -> MRU
        assert(c.size() == 2);
        int v = 0;
        assert(c.get("a", v) && v == 11);
        assert((c.keysLRUToMRU() == std::vector<std::string>{"b", "a"}));
        c.put("c", 3);                                  // evicts LRU "b"
        assert(!c.get("b", v) && c.get("a", v) && v == 11 && c.get("c", v) && v == 3);
    }

    // Erase: removes entry, returns false for missing keys.
    {
        LRUCache<int, int> c(4);
        int v = 0;
        c.put(7, 70);
        assert(c.erase(7) && !c.erase(7) && c.empty());
        c.put(1, 1); c.put(2, 2);
        assert(c.erase(1) && !c.get(1, v) && c.size() == 1);
        assert((c.keysLRUToMRU() == std::vector<int>{2}));
    }

    // Concurrent access from 4 threads: put/get/erase on overlapping keys.
    {
        constexpr int kCap = 50, kIters = 2000;
        LRUCache<int, int> c(kCap);
        auto worker = [&](int id) {
            for (int i = 0; i < kIters; ++i) {
                int key = (id * kIters + i) % (kCap * 2);
                c.put(key, key * 10);                   // value always key*10
                int g = key + 1, v = 0;
                if (c.get(g, v)) assert(v == g * 10);  // any hit must hold put value
                if (i % 3 == 0) c.erase(key);
            }
        };
        std::thread t1(worker, 0), t2(worker, 1), t3(worker, 2), t4(worker, 3);
        t1.join(); t2.join(); t3.join(); t4.join();
        assert(c.size() <= static_cast<std::size_t>(kCap));
        assert(c.keysLRUToMRU().size() == c.size());   // map/list stay consistent
    }

    return 0;
}
