// Thread-safe LRU cache template (C++17) with self-contained unit tests.
#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename Key, typename Value>
class LruCache {
public:
    explicit LruCache(std::size_t capacity = 16) : capacity_(capacity) {}

    bool get(const Key& key, Value& out) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        entries_.splice(entries_.begin(), entries_, it->second);  // mark MRU
        out = it->second->second;
        return true;
    }

    void put(const Key& key, const Value& value) {
        if (capacity_ == 0) return;
        std::lock_guard<std::mutex> lock(mutex_);
        if (auto it = index_.find(key); it != index_.end()) {
            it->second->second = value;
            entries_.splice(entries_.begin(), entries_, it->second);
            return;
        }
        entries_.emplace_front(key, value);          // front == MRU
        index_.emplace(key, entries_.begin());
        while (entries_.size() > capacity_) {        // evict LRU tail
            index_.erase(entries_.back().first);
            entries_.pop_back();
        }
    }

    bool erase(const Key& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        entries_.erase(it->second);
        index_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return entries_.size();
    }

    // Keys ordered least-recently-used first; back is most recent.
    std::vector<Key> lruOrder() const {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<Key> keys;
        keys.reserve(entries_.size());
        for (const auto& e : entries_) keys.push_back(e.first);
        return keys;
    }

private:
    using List = std::list<std::pair<Key, Value>>;
    std::size_t capacity_;
    mutable std::mutex mutex_;
    List entries_;
    std::unordered_map<Key, typename List::iterator> index_;
};

int main() {
    // 1. Eviction order: get() refreshes recency, overflow drops the LRU key.
    {
        LruCache<int, int> cache(3);
        cache.put(1, 10); cache.put(2, 20); cache.put(3, 30);
        int v = 0;
        assert(cache.get(1, v) && v == 10);
        assert(cache.get(4, v) == false);
        cache.put(4, 40);
        const std::vector<int> expected = {3, 1, 4};
        assert(cache.size() == 3);
        assert(cache.lruOrder() == expected);
        assert(cache.get(2, v) == false);
        assert(cache.get(1, v) && v == 10);
        assert(cache.get(3, v) && v == 30);
        assert(cache.get(4, v) && v == 40);
    }

    // 2. Updating an existing key replaces the value, keeps size, refreshes order.
    {
        LruCache<std::string, int> cache(2);
        cache.put("a", 1); cache.put("b", 2); cache.put("a", 100);
        assert(cache.size() == 2);
        int v = 0;
        assert(cache.get("a", v) && v == 100);
        cache.put("c", 3);
        assert(cache.get("b", v) == false);
        assert(cache.get("a", v) && v == 100);
        assert(cache.get("c", v) && v == 3);
    }

    // 3. Erase removes the entry; capacity accounting stays correct.
    {
        LruCache<int, int> cache(4);
        for (int i = 0; i < 4; ++i) cache.put(i, i * i);
        int v = 0;
        assert(cache.erase(2) == true);
        assert(cache.erase(2) == false);
        assert(cache.size() == 3 && cache.get(2, v) == false);
        const std::vector<int> expected = {0, 1, 3};
        assert(cache.lruOrder() == expected);
        cache.put(9, 81);   // fills to capacity, no eviction
        cache.put(10, 100); // evicts 0
        assert(cache.size() == 4 && cache.get(0, v) == false);
        assert(cache.get(9, v) && v == 81);
    }

    // 4. Zero capacity stores nothing.
    {
        LruCache<int, int> cache(0);
        cache.put(1, 1);
        int v = 0;
        assert(cache.size() == 0 && cache.get(1, v) == false);
    }

    // 5. Four threads: disjoint key spaces, cross-thread reads, erases, eviction.
    {
        const std::size_t cap = 500, per = 200;
        const int threads = 4;
        LruCache<int, int> cache(cap);
        std::vector<std::thread> pool;
        for (int t = 0; t < threads; ++t) {
            pool.emplace_back([&cache, t, per] {
                const int base = t * per;
                int v = 0;
                for (int i = 0; i < per; ++i) {
                    cache.put(base + i, base + i);
                    if (i % 3 == 0) cache.get(base + i, v);
                    if (i % 7 == 0) cache.get(((t + 1) % threads) * per, v);
                    if (i % 11 == 0) cache.erase(base + i);
                    assert(cache.size() <= cap);
                }
            });
        }
        for (auto& th : pool) th.join();
        assert(cache.size() <= cap);
        int v = 0;
        for (int k = 0; k < threads * per; ++k)
            if (cache.get(k, v)) assert(v == k);  // no value corruption
    }

    // 6. Heavy contention on one small key space with mixed operations.
    {
        LruCache<int, int> cache(8);
        std::vector<std::thread> pool;
        for (int t = 0; t < 4; ++t) {
            pool.emplace_back([&cache, t] {
                int v = 0;
                for (int i = 0; i < 5000; ++i) {
                    const int key = (i + t) % 16;
                    if (i % 4 == 0) cache.put(key, key * 3);
                    if (i % 4 == 1) cache.get(key, v);
                    if (i % 4 == 2) cache.erase(key);
                    if (i % 4 == 3) cache.put(key, key * 3);
                    assert(cache.size() <= 8);
                }
            });
        }
        for (auto& th : pool) th.join();
        assert(cache.size() <= 8);
        int v = 0;
        for (int k = 0; k < 16; ++k)
            if (cache.get(k, v)) assert(v == k * 3);
    }

    return 0;
}
