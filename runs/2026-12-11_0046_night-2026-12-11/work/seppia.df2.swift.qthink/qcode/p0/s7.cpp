#include <cassert>
#include <cstddef>
#include <cstdio>
#include <list>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Thread-safe LRU cache: front of items_ is most recently used.
template <typename Key, typename Value>
class LruCache {
public:
    explicit LruCache(std::size_t capacity) : capacity_(capacity) {}

    // Returns the value for |key| (nullopt if absent) and marks it most-recently-used.
    std::optional<Value> get(const Key& key) {
        std::lock_guard<std::mutex> guard(mtx_);
        auto slot = index_.find(key);
        if (slot == index_.end()) return std::nullopt;
        items_.splice(items_.begin(), items_, slot->second);  // iterator stays valid
        return slot->second->second;
    }

    // Inserts or overwrites |key|, evicting least-recently-used entries beyond capacity.
    void put(const Key& key, const Value& value) {
        std::lock_guard<std::mutex> guard(mtx_);
        if (auto slot = index_.find(key); slot != index_.end()) {
            slot->second->second = value;
            items_.splice(items_.begin(), items_, slot->second);
            return;
        }
        if (capacity_ == 0) return;
        items_.emplace_front(key, value);
        index_.emplace(key, items_.begin());
        while (items_.size() > capacity_) {
            index_.erase(items_.back().first);
            items_.pop_back();
        }
    }

    // Removes |key|; true if it was present.
    bool erase(const Key& key) {
        std::lock_guard<std::mutex> guard(mtx_);
        auto slot = index_.find(key);
        if (slot == index_.end()) return false;
        items_.erase(slot->second);
        index_.erase(slot);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> guard(mtx_);
        return index_.size();
    }

    // Test helper: keys ordered most-recently-used first.
    std::vector<Key> order() const {
        std::lock_guard<std::mutex> guard(mtx_);
        std::vector<Key> out;
        out.reserve(items_.size());
        for (const auto& entry : items_) out.push_back(entry.first);
        return out;
    }

private:
    using Entry = std::pair<Key, Value>;
    using ListIt = typename std::list<Entry>::iterator;
    std::list<Entry> items_;
    std::unordered_map<Key, ListIt> index_;
    std::size_t capacity_;
    mutable std::mutex mtx_;
};

static void testEvictionOrder() {
    LruCache<int, std::string> cache(3);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");
    assert(cache.order() == std::vector<int>({3, 2, 1}));
    assert(cache.get(1) == std::optional<std::string>("one"));  // 1 becomes MRU
    cache.put(4, "four");                                        // 2 was LRU -> evicted
    assert(cache.order() == std::vector<int>({4, 1, 3}));
    assert(!cache.get(2).has_value());
    assert(cache.size() == 3);
}

static void testUpdateExistingKey() {
    LruCache<std::string, int> cache(2);
    cache.put("a", 1);
    cache.put("b", 2);
    cache.put("a", 7);                       // overwrite, no growth
    assert(cache.size() == 2);
    assert(cache.get("a") == std::optional<int>(7));
    cache.put("c", 3);                       // "b" still LRU, "a" was refreshed
    assert(cache.order() == std::vector<std::string>({"c", "a"}));
    assert(!cache.get("b"));
}

static void testErase() {
    LruCache<int, int> cache(4);
    for (int i = 0; i < 4; ++i) cache.put(i, i * 10);
    assert(cache.erase(2));
    assert(!cache.get(2));
    assert(!cache.erase(2));                 // already gone
    assert(!cache.erase(99));                // never present
    assert(cache.size() == 3);
    assert(cache.order() == std::vector<int>({3, 1, 0}));
    cache.put(9, 90);                        // over capacity -> evicts 0
    assert(cache.size() == 4);
    assert(!cache.get(0));
}

static void testZeroCapacity() {
    LruCache<int, int> cache(0);
    cache.put(1, 1);
    cache.put(2, 2);
    assert(cache.size() == 0);
    assert(!cache.get(1));
}

static void testConcurrentAccess() {
    constexpr int kKeys = 200, kIters = 5000, kThreads = 4;
    LruCache<int, long long> cache(kKeys / 2);
    std::vector<std::thread> workers;
    workers.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t) {
        workers.emplace_back([&, t] {
            unsigned long long state = 12345ull + 7919ull * static_cast<unsigned long long>(t);
            for (int i = 0; i < kIters; ++i) {
                state = state * 6364136223846793005ull + 1442695040888963407ull;
                int key = static_cast<int>((state >> 33) % static_cast<unsigned long long>(kKeys));
                cache.put(key, static_cast<long long>(i));
                (void)cache.get(key);
                if (i % 17 == 0) (void)cache.erase(key);
            }
        });
    }
    for (auto& worker : workers) worker.join();
    assert(cache.size() == static_cast<std::size_t>(kKeys / 2));  // capped, no corruption
    for (const int key : cache.order()) {
        assert(key >= 0 && key < kKeys);
        assert(cache.get(key).has_value());
    }
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testZeroCapacity();
    testConcurrentAccess();
    std::puts("all LRU cache tests passed");
    return 0;
}
