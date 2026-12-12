#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        list_.splice(list_.begin(), list_, it->second); // mark as most recently used
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        if (capacity_ == 0) return; // zero capacity: never store anything
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) { // update existing key
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        if (list_.size() == capacity_) evictLRU();
        list_.emplace_front(key, value);
        map_[key] = list_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second);
        map_.erase(it);
        return true;
    }

    bool contains(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.find(key) != map_.end();
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.size();
    }

    std::size_t capacity() const { return capacity_; }

private:
    void evictLRU() { // caller holds the lock; back() is least recently used
        const K oldKey = list_.back().first;
        map_.erase(oldKey);
        list_.pop_back();
    }

    mutable std::mutex mutex_;
    std::list<std::pair<K, V>> list_; // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
    std::size_t capacity_;
};

int main() {
    // Eviction order: least recently used key is evicted.
    {
        LRUCache<int, std::string> c(2);
        c.put(1, "one");
        c.put(2, "two");
        assert(c.get(1).value() == "one"); // touch 1 -> 2 becomes LRU
        c.put(3, "three");                 // evicts 2
        assert(!c.contains(2));
        assert(c.get(1).has_value() && c.get(3).has_value());
        assert(c.size() == 2);
    }

    // Updating an existing key keeps size and refreshes recency.
    {
        LRUCache<int, int> c(2);
        c.put(1, 10);
        c.put(2, 20);
        c.put(1, 11);            // update in place, 1 becomes MRU
        assert(c.size() == 2);
        assert(c.get(1).value() == 11);
        c.put(3, 30);            // evicts 2, not 1
        assert(!c.contains(2) && c.contains(1) && c.contains(3));
    }

    // Erase semantics.
    {
        LRUCache<std::string, int> c(3);
        c.put("a", 1); c.put("b", 2); c.put("c", 3);
        assert(!c.erase("zz"));
        assert(c.erase("b"));
        assert(c.size() == 2 && !c.contains("b"));
        assert(!c.erase("b"));
        c.put("d", 4);           // evicts LRU "a"
        assert(!c.contains("a") && c.contains("c") && c.contains("d"));
    }

    // Zero capacity discards all writes.
    {
        LRUCache<int, int> c(0);
        c.put(1, 1);
        assert(c.size() == 0 && !c.get(1).has_value());
    }

    // Concurrency: 4 threads hammering a small cache.
    {
        LRUCache<int, int> c(16);
        for (int i = 0; i < 16; ++i) c.put(i, i);
        std::vector<std::thread> threads;
        for (int t = 0; t < 4; ++t) {
            threads.emplace_back([&c, t] {
                for (int i = 0; i < 2000; ++i) {
                    int key = (t * 7919 + i * 31) % 100;
                    c.put(key, key * 2);
                    c.get(key);
                    if (i % 5 == 0) c.erase((key + 1) % 100);
                }
            });
        }
        for (auto& th : threads) th.join();
        assert(c.size() <= c.capacity());
        for (int k = 0; k < 100; ++k) {
            auto v = c.get(k);
            if (v.has_value()) assert(v.value() == k * 2);
        }
    }

    return 0;
}
