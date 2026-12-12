#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {
        assert(capacity > 0);
    }

    // Returns value if present and marks key as most recently used.
    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        entries_.splice(entries_.begin(), entries_, it->second);  // MRU
        return it->second->second;
    }

    // Inserts or updates a key; evicts least recently used entry if over capacity.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (auto it = map_.find(key); it != map_.end()) {
            it->second->second = value;
            entries_.splice(entries_.begin(), entries_, it->second);
            return;
        }
        entries_.emplace_front(key, value);
        map_.emplace(key, entries_.begin());
        if (map_.size() > capacity_) {
            map_.erase(std::prev(entries_.end())->first);
            entries_.pop_back();
        }
    }

    // Removes key; returns true if it was present.
    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        entries_.erase(it->second);
        map_.erase(it);
        return true;
    }

    // Presence check that does NOT affect recency order (useful for tests).
    bool contains(const K& key) const {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.find(key) != map_.end();
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.size();
    }

private:
    mutable std::mutex mutex_;
    std::size_t capacity_;
    std::list<std::pair<K, V>> entries_;  // front = most recently used
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Test 1: eviction order (get refreshes recency, LRU entry is evicted).
    {
        LRUCache<int, std::string> c(2);
        c.put(1, "one");
        c.put(2, "two");
        assert(c.get(1) == "one");     // 1 becomes MRU; 2 is LRU
        c.put(3, "three");             // evicts 2
        assert(!c.contains(2));
        assert(c.get(3) == "three");
        assert(c.get(1) == "one");
        assert(c.size() == 2);
    }

    // Test 2: updating an existing key keeps size and refreshes recency.
    {
        LRUCache<int, int> u(2);
        u.put(1, 100);
        u.put(2, 200);
        u.put(1, 111);                 // in-place update, 1 becomes MRU
        assert(u.size() == 2);
        assert(u.get(1) == 111);
        u.put(3, 333);                 // evicts 2, not 1
        assert(!u.contains(2));
        assert(u.get(1) == 111);
        assert(u.get(3) == 333);
    }

    // Test 3: erase removes entries without breaking eviction bookkeeping.
    {
        LRUCache<int, int> e(3);
        for (int i = 0; i < 3; ++i) e.put(i, i);
        assert(e.erase(1) && !e.erase(1));
        assert(e.size() == 2 && !e.contains(1));
        assert(e.get(0) && e.get(2));  // recency now 2 > 0
        e.put(3, 3);                   // no eviction (size == capacity)
        assert(e.contains(3));
        e.put(4, 4);                   // evicts 0 (LRU)
        assert(!e.contains(0) && e.contains(2) && e.contains(3));
    }

    // Test 4: concurrent access from 4 threads (puts, gets, erases, misses).
    {
        LRUCache<int, int> cc(32);
        std::vector<std::thread> threads;
        for (int t = 0; t < 4; ++t) {
            threads.emplace_back([&cc, t] {
                for (int i = 0; i < 5000; ++i) {
                    int key = t * 10000 + i % 50;
                    cc.put(key, i);
                    (void)cc.get(key);
                    if (i % 7 == 0) cc.erase(key);
                    if (i % 101 == 0) (void)cc.get(t * 10000 + 9999);  // miss
                    if (i % 251 == 0) (void)cc.size();
                }
            });
        }
        for (auto& th : threads) th.join();
        assert(cc.size() <= 32);
    }

    return 0;
}
