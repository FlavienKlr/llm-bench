#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Thread-safe LRU cache: get / put / erase with capacity-based eviction.
template <typename K, typename V>
class LRUCache {
public:
    using ListType = std::list<std::pair<K, V>>;

    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    bool get(const K& key, V& out) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.splice(items_.begin(), items_, it->second);  // mark as MRU
        out = it->second->second;
        return true;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (capacity_ == 0) return;
        auto it = map_.find(key);
        if (it != map_.end()) {                  // update existing key
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        if (map_.size() >= capacity_) {          // evict least recently used
            map_.erase(items_.back().first);
            items_.pop_back();
        }
        items_.push_front({key, value});
        map_[key] = items_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.size();
    }

private:
    std::size_t capacity_;
    mutable std::mutex mutex_;
    ListType items_;  // front = most recently used
    std::unordered_map<K, typename ListType::iterator> map_;
};

int main() {
    // Eviction order: get() refreshes recency; put() evicts the LRU entry.
    {
        LRUCache<int, std::string> c(2);
        int v = 0;
        std::string s;
        c.put(1, "one");
        c.put(2, "two");
        assert(c.get(1, s) && s == "one");  // 1 becomes MRU
        c.put(3, "three");                  // evicts 2
        assert(!c.get(2, v));
        assert(c.get(1, s) && s == "one");
        assert(c.get(3, s) && s == "three");
        assert(c.size() == 2);
    }

    // Updating an existing key overwrites the value and refreshes recency.
    {
        LRUCache<int, int> c(2);
        int v = 0;
        c.put(1, 1);
        c.put(2, 2);
        c.put(1, 11);   // update in place; no growth, 1 becomes MRU
        assert(c.size() == 2);
        c.put(3, 3);    // must evict 2, not 1
        assert(!c.get(2, v));
        assert(c.get(1, v) && v == 11);
        assert(c.get(3, v) && v == 3);
    }

    // Erase.
    {
        LRUCache<int, int> c(3);
        int v = 0;
        c.put(1, 10);
        c.put(2, 20);
        assert(c.erase(1));
        assert(!c.get(1, v));
        assert(!c.erase(1));           // erasing again fails
        assert(c.size() == 1 && c.get(2, v) && v == 20);
    }

    // Concurrent access from 4 threads: no data races, size invariant holds.
    {
        LRUCache<int, int> c(50);
        std::vector<std::thread> threads;
        for (int t = 0; t < 4; ++t) {
            threads.emplace_back([&c, t] {
                for (int i = 0; i < 500; ++i) {
                    int key = t * 1000 + i;
                    c.put(key, key * 2);
                    int v = 0;
                    if (c.get(key, v)) assert(v == key * 2);
                    if (i > 0 && i % 7 == 0) c.erase(key - 1);
                    (void)c.size();
                }
            });
        }
        for (auto& th : threads) th.join();
        assert(c.size() <= 50);
    }

    return 0;
}
