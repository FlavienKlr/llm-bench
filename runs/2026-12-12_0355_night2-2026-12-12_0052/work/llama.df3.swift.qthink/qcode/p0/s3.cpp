#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <class K, class V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {
        assert(capacity > 0);
    }

    // Returns value if key present (marks it most-recently used), else nullopt.
    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        list_.splice(list_.begin(), list_, it->second);  // move to front
        return it->second->second;
    }

    // Inserts or updates key, marks it most-recently used, evicts LRU if over capacity.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        if (list_.size() == capacity_) {
            map_.erase(list_.back().first);
            list_.pop_back();
        }
        list_.emplace_front(key, value);
        map_[key] = list_.begin();
    }

    // Returns true if the key was present and removed.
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
        return list_.size();
    }

private:
    mutable std::mutex mutex_;
    std::size_t capacity_;
    std::list<std::pair<K, V>> list_;  // front = most recently used
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Eviction order: least-recently-used key is evicted.
    {
        LRUCache<int, std::string> c(2);
        c.put(1, "one");
        c.put(2, "two");
        assert(c.get(1).value() == "one");  // touches 1, so 2 becomes LRU
        c.put(3, "three");                  // evicts 2
        assert(!c.get(2).has_value());
        assert(c.get(1).value() == "one");
        assert(c.get(3).value() == "three");
        assert(c.size() == 2);
    }

    // Updating an existing key replaces the value and refreshes recency.
    {
        LRUCache<int, int> c(2);
        c.put(1, 10);
        c.put(2, 20);
        c.put(1, 11);           // update, not insert
        assert(c.size() == 2);
        assert(c.get(1).value() == 11);
        c.put(3, 30);           // evicts 2 (1 was refreshed)
        assert(!c.get(2).has_value());
        assert(c.size() == 2);
    }

    // Erase.
    {
        LRUCache<int, int> c(3);
        c.put(1, 1);
        c.put(2, 2);
        assert(c.erase(2) == true);
        assert(c.erase(2) == false);
        assert(!c.get(2).has_value());
        assert(c.get(1).value() == 1);
        assert(c.size() == 1);
    }

    // Concurrent access from 4 threads.
    {
        LRUCache<int, int> c(64);
        std::vector<std::thread> threads;
        for (int t = 0; t < 4; ++t) {
            threads.emplace_back([&c, t] {
                for (int i = 0; i < 10000; ++i) {
                    int key = (t * 10000 + i) % 200;
                    if (i % 3 == 0) c.put(key, key * 10 + t);
                    else if (i % 3 == 1) c.get(key);
                    else c.erase(key);
                    assert(c.size() <= 64);
                }
            });
        }
        for (auto& th : threads) th.join();
        assert(c.size() <= 64);
    }

    // Single-threaded churn: capacity invariant holds.
    {
        LRUCache<int, int> c(5);
        for (int i = 0; i < 1000; ++i) {
            c.put(i % 13, i);
            assert(c.size() <= 5);
        }
        for (int i = 1000 - 5; i < 1000; ++i) assert(c.get(i % 13).has_value());
    }

    return 0;
}
