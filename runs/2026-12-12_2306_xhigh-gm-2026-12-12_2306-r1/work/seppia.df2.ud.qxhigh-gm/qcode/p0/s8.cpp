// Thread-safe LRU cache (C++17): std::list + std::unordered_map, guarded by std::mutex.
#include <algorithm>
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
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {
        assert(capacity_ > 0);
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {                        // existing key: update in place
            it->second->second = value;
            lru_.splice(lru_.begin(), lru_, it->second);  // ... and refresh recency.
            return;
        }
        if (lru_.size() >= capacity_) {                // full: evict LRU (back).
            map_.erase(lru_.back().first);
            lru_.pop_back();
        }
        lru_.push_front(std::make_pair(key, value));
        map_[key] = lru_.begin();
    }

    bool get(const K& key, V& out) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        lru_.splice(lru_.begin(), lru_, it->second);  // promote to MRU.
        out = it->second->second;
        return true;
    }

    bool contains(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.find(key) != map_.end();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        lru_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.size();
    }

    // Snapshot of keys ordered most-recently-used first (for tests).
    std::vector<K> keysMRUtoLRU() const {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<K> keys;
        keys.reserve(lru_.size());
        for (const auto& kv : lru_) keys.push_back(kv.first);
        return keys;
    }

private:
    std::size_t capacity_;
    mutable std::mutex mutex_;
    std::list<std::pair<K, V>> lru_;  // front = MRU, back = LRU.
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Eviction order.
    {
        LRUCache<int, int> c(3);
        int v = 0; (void)v;
        c.put(1, 10); c.put(2, 20); c.put(3, 30);
        assert(c.get(1, v) && v == 10);   // 1 is MRU now; LRU is 2.
        c.put(4, 40);                     // evicts 2.
        assert(!c.contains(2));
        assert(c.contains(1) && c.contains(3) && c.contains(4));
        const std::vector<int> expected{4, 1, 3};  // MRU -> LRU.
        assert(c.keysMRUtoLRU() == expected);
    }

    // Updating existing keys.
    {
        LRUCache<int, std::string> c(2);
        std::string s;
        c.put(1, "a"); c.put(2, "b");
        c.put(1, "updated");   // overwrites value and refreshes recency.
        assert(c.size() == 2);
        c.put(3, "c");         // must evict 2 (LRU), not 1.
        assert(!c.contains(2) && c.contains(1) && c.contains(3));
        assert(c.get(1, s) && s == "updated");
        assert(c.get(3, s) && s == "c");
    }

    // Erase.
    {
        LRUCache<int, int> c(3);
        int v = 0; (void)v;
        c.put(7, 70); c.put(8, 80);
        assert(c.erase(7));
        assert(!c.erase(7));            // no-op on missing key.
        assert(c.size() == 1);
        assert(!c.get(7, v) && !c.contains(7));
        c.put(9, 90);
        assert(c.size() == 2 && c.contains(8) && c.contains(9));
    }

    // Capacity eviction over many inserts.
    {
        LRUCache<int, int> c(100);
        for (int i = 0; i < 250; ++i) c.put(i, i);
        assert(c.size() == 100);
        assert(!c.contains(0) && !c.contains(149) && c.contains(249));
    }

    // Concurrent access from 4 threads.
    {
        const int perThread = 2000;
        LRUCache<int, int> c(200);       // 8000 distinct keys >> 200 capacity.
        std::vector<std::thread> threads;
        for (int t = 0; t < 4; ++t) {
            threads.emplace_back([&c, t, perThread] {
                for (int i = 0; i < perThread; ++i) {
                    c.put(t * perThread + i, i);  // disjoint ranges per thread.
                    int out = 0;
                    (void)c.get(i % 500, out);    // read traffic; may hit or miss.
                }
            });
        }
        for (auto& th : threads) th.join();
        assert(c.size() == 200);        // exactly at capacity, never over.
        std::vector<int> keys = c.keysMRUtoLRU();
        assert(keys.size() == c.size());
        std::sort(keys.begin(), keys.end());
        assert(std::unique(keys.begin(), keys.end()) == keys.end());  // no dupes.
        assert(c.contains(3 * perThread + perThread - 1));  // last key survives.
    }

    return 0;
}
