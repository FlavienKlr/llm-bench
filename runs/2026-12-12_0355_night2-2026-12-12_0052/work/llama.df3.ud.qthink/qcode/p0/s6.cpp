// Thread-safe LRU cache (C++17) with plain-assert unit tests.
#include <cassert>
#include <cstddef>
#include <iostream>
#include <iterator>
#include <list>
#include <mutex>
#include <optional>
#include <random>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename Key, typename Value>
class LruCache {
public:
    explicit LruCache(std::size_t capacity = 16) : capacity_(capacity) {
        assert(capacity > 0 && "capacity must be positive");
    }

    // Returns false on miss. A hit refreshes the key (it becomes most recently used).
    bool get(const Key& key, Value& out) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        entries_.splice(entries_.begin(), entries_, it->second);
        out = it->second->second;
        return true;
    }

    std::optional<Value> get(const Key& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return std::nullopt;
        entries_.splice(entries_.begin(), entries_, it->second);
        return it->second->second;
    }

    void put(const Key& key, Value value) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (auto it = index_.find(key); it != index_.end()) {   // update in place
            it->second->second = std::move(value);
            entries_.splice(entries_.begin(), entries_, it->second);
            return;
        }
        entries_.emplace_front(key, std::move(value));
        index_.emplace(key, entries_.begin());
        if (entries_.size() > capacity_) {                       // evict LRU tail
            auto lru = std::prev(entries_.end());
            index_.erase(lru->first);
            entries_.erase(lru);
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

    void clear() {
        std::lock_guard<std::mutex> lock(mutex_);
        entries_.clear();
        index_.clear();
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return entries_.size();
    }
    bool empty() const { return size() == 0; }
    std::size_t capacity() const { return capacity_; }

    std::vector<Key> order() const {  // diagnostic: MRU first
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<Key> keys;
        keys.reserve(entries_.size());
        for (const auto& entry : entries_) keys.push_back(entry.first);
        return keys;
    }

private:
    using Entry = std::pair<Key, Value>;
    using EntryList = std::list<Entry>;

    EntryList entries_;                                       // front == most recently used
    std::unordered_map<Key, typename EntryList::iterator> index_;
    std::size_t capacity_;
    mutable std::mutex mutex_;
};

static void testBasicGetPut() {
    LruCache<int, std::string> cache(2);
    std::string out;
    assert(cache.empty() && cache.size() == 0);
    assert(!cache.get("a", out));
    cache.put(1, "one");
    cache.put(2, "two");
    assert(cache.size() == 2 && !cache.empty());
    assert(cache.get(1, out) && out == "one");
    assert(cache.get(2, out) && out == "two");
    assert(!cache.get(3, out));
    assert(*cache.get(2) == "two");
}

static void testEvictionOrder() {
    LruCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.order() == std::vector<int>({3, 2, 1}));
    int out = 0;
    assert(cache.get(1, out) && out == 10);   // 1 becomes MRU, 2 is now the LRU
    assert(cache.order() == std::vector<int>({1, 3, 2}));
    cache.put(4, 40);                          // evicts key 2
    assert(cache.size() == 3);
    assert(!cache.get(2, out) && cache.get(1, out) && cache.get(3, out) && cache.get(4, out));
    cache.put(5, 50);                          // evicts key 3 (oldest survivor)
    assert(!cache.get(3, out) && !cache.get(2, out));
    assert(cache.get(1, out) && cache.get(4, out) && cache.get(5, out));
    assert(cache.order() == std::vector<int>({5, 4, 1}));
}

static void testUpdateExistingKey() {
    LruCache<std::string, int> cache(2);
    cache.put("a", 1);
    cache.put("b", 2);
    cache.put("a", 11);                         // update, no eviction
    assert(cache.size() == 2);
    int out = 0;
    assert(cache.get("a", out) && out == 11);
    assert(cache.order() == std::vector<std::string>({"a", "b"}));
    cache.put("c", 3);                          // evicts "b", not "a"
    assert(!cache.get("b", out) && cache.get("a", out) && out == 11);
}

static void testErase() {
    LruCache<int, int> cache(3);
    cache.put(1, 1);
    cache.put(2, 2);
    int out = 0;
    assert(!cache.erase(99));
    assert(cache.erase(1) && cache.size() == 1);
    assert(!cache.get(1, out));
    cache.put(1, 100);                          // key is reusable after erase
    assert(cache.size() == 2 && cache.get(1, out) && out == 100);
    cache.erase(2);
    cache.clear();
    assert(cache.size() == 0 && cache.empty() && !cache.get(1, out));
}

static void testConcurrentAccess() {
    // 4 threads, disjoint key ranges, shared cache smaller than the working set.
    constexpr std::size_t kCapacity = 32, kKeysPerThread = 64, kIters = 20000;
    LruCache<int, int> cache(kCapacity);
    std::vector<std::thread> workers;
    workers.reserve(4);
    for (int t = 0; t < 4; ++t) {
        workers.emplace_back([&cache, t] {
            std::mt19937 rng(static_cast<unsigned>(t) * 7919u + 1u);
            for (std::size_t i = 0; i < kIters; ++i) {
                int key = t * 1000 + static_cast<int>(rng() % kKeysPerThread);
                cache.put(key, key);            // value is uniquely determined by key
                int out = -1;
                if (cache.get(key, out)) assert(out == key);   // never a stale value
                if (rng() % 8 == 0) cache.erase(key);
                assert(cache.size() <= cache.capacity());
                assert(cache.get(key + 1000000).has_value() == false);
            }
        });
    }
    for (auto& worker : workers) worker.join();
    assert(cache.size() <= kCapacity);

    // 4 threads hammering the same small key set (maximum lock contention).
    LruCache<int, int> hot(8);
    for (int k = 0; k < 8; ++k) hot.put(k, k);
    std::vector<std::thread> hotWorkers;
    for (int t = 0; t < 4; ++t) {
        hotWorkers.emplace_back([&hot, t] {
            for (int i = 0; i < 20000; ++i) {
                int key = (i + t) % 8;
                hot.put(key, key);
                int out = -1;
                assert(hot.get(key, out) && out == key);
            }
        });
    }
    for (auto& worker : hotWorkers) worker.join();
    assert(hot.size() == 8);
    for (int k = 0; k < 8; ++k) assert(*hot.get(k) == k);
}

int main() {
    testBasicGetPut();
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrentAccess();
    std::cout << "All LRU cache tests passed.\n";
    return 0;
}
