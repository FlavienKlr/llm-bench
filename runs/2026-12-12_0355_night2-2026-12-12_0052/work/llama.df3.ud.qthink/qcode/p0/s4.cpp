#include <algorithm>
#include <atomic>
#include <cassert>
#include <chrono>
#include <iostream>
#include <list>
#include <mutex>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Thread-safe Least-Recently-Used cache: front of the list is most recent.
template <typename Key, typename Value>
class LruCache {
public:
    explicit LruCache(std::size_t capacity) : capacity_(capacity) {
        if (capacity == 0) throw std::invalid_argument("capacity must be > 0");
    }
    LruCache(const LruCache&) = delete;
    LruCache& operator=(const LruCache&) = delete;

    // Returns a copy of the value and marks the entry most-recently-used.
    std::optional<Value> get(const Key& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return std::nullopt;
        entries_.splice(entries_.begin(), entries_, it->second);
        return std::optional<Value>(it->second->second);
    }

    void put(const Key& key, const Value& value) { insert(key, value); }
    void put(Key&& key, Value&& value) { insert(std::move(key), std::move(value)); }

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
        return index_.size();
    }
    std::size_t capacity() const { return capacity_; }
    bool empty() const { return size() == 0; }

    // Diagnostic helper: keys ordered from most- to least-recently-used.
    std::vector<Key> keysFromMruToLru() const {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<Key> keys;
        keys.reserve(entries_.size());
        for (const auto& entry : entries_) keys.push_back(entry.first);
        return keys;
    }

private:
    using Entry = std::pair<Key, Value>;
    using List = std::list<Entry>;

    template <typename K, typename V>
    void insert(K&& key, V&& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it != index_.end()) {                      // existing key: update in place
            it->second->second = std::forward<V>(value);
            entries_.splice(entries_.begin(), entries_, it->second);
            return;
        }
        if (entries_.size() >= capacity_) {            // evict least-recently-used
            auto lru = std::prev(entries_.end());
            index_.erase(lru->first);
            entries_.erase(lru);
        }
        entries_.emplace_front(std::forward<K>(key), std::forward<V>(value));
        index_.emplace(entries_.front().first, entries_.begin());
    }

    mutable std::mutex mutex_;
    std::size_t capacity_;
    List entries_;
    std::unordered_map<Key, typename List::iterator> index_;
};

int main() {
    // 1. Eviction order: get() refreshes recency, so the LRU entry is evicted.
    {
        LruCache<int, std::string> cache(3);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(3, "three");
        assert(cache.get(1).value_or("") == "one");   // 1 becomes most recent
        cache.put(4, "four");                         // evicts 2 (least recent)
        assert(!cache.get(2).has_value());
        assert(cache.get(1).has_value() && cache.get(3).has_value());
        assert(cache.get(4).value_or("") == "four");
        assert(cache.size() == 3);
        assert((cache.keysFromMruToLru() == std::vector<int>{4, 1, 3}));
    }

    // 2. Updating an existing key replaces the value without growing or evicting.
    {
        LruCache<int, int> cache(2);
        cache.put(10, 100);
        cache.put(20, 200);
        cache.put(10, 111);
        assert(cache.size() == 2);
        assert(cache.get(10).value_or(-1) == 111);
        assert((cache.keysFromMruToLru() == std::vector<int>({10, 20})));
        cache.put(30, 300);                           // now evicts 20
        assert(!cache.get(20).has_value());
        assert(cache.get(10).value_or(-1) == 111);
        assert(cache.get(30).value_or(-1) == 300);
        assert(cache.size() == cache.capacity());
    }

    // 3. Erase removes a key; its slot must not be chosen for a later eviction.
    {
        LruCache<int, int> cache(4);
        for (int i = 0; i < 4; ++i) cache.put(i, i * i);
        assert(cache.erase(2));
        assert(!cache.erase(2));
        assert(cache.size() == 3);
        assert(!cache.get(2).has_value());
        cache.put(9, 90);                             // evicts 0 (true LRU), not erased 2
        assert(!cache.get(0).has_value());
        assert(cache.get(2 + 0).has_value());         // 2 was erased, must be absent below
        assert(!cache.get(2).has_value());
        assert(cache.get(3).has_value() && cache.get(9).value_or(-1) == 90);
        assert(cache.size() == 4);
        assert((cache.keysFromMruToLru() == std::vector<int>({9, 3, 1})));
    }

    // 4. Concurrent access from four threads: no data races, no lost invariant.
    {
        constexpr std::size_t kCapacity = 64;
        constexpr int kKeySpace = 256;
        constexpr int kIterations = 20000;
        LruCache<int, int> cache(kCapacity);
        std::atomic<long> ops{0};
        std::vector<std::thread> threads;
        threads.reserve(4);
        for (int t = 0; t < 4; ++t) {
            threads.emplace_back([&cache, &ops, t] {
                std::mt19937 rng(0xC0FFEEu + static_cast<unsigned>(t));
                std::uniform_int_distribution<int> keyDist(0, kKeySpace - 1);
                for (int i = 0; i < kIterations; ++i) {
                    const int k = keyDist(rng);
                    switch (rng() % 3u) {
                        case 0: cache.put(k, k * 1000 + i); break;
                        case 1: {
                            auto v = cache.get(k);
                            if (v) assert(*v >= 0);
                            break;
                        }
                        default: cache.erase(k); break;
                    }
                    ops.fetch_add(1, std::memory_order_relaxed);
                }
            });
        }
        for (auto& th : threads) th.join();
        assert(ops.load() == 4L * kIterations);
        assert(cache.size() <= kCapacity);
        assert(cache.keysFromMruToLru().size() == cache.size());  // map/list stay in sync
        assert(!cache.get(-1).has_value());
        assert(!cache.empty() || cache.size() == 0);
    }

    std::cout << "all LRU cache tests passed\n";
    return 0;
}
