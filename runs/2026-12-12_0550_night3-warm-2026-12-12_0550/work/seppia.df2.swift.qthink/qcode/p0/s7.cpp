#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <optional>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

namespace lru {

// Thread-safe LRU cache: fixed capacity, least-recently-used entries evicted on overflow.
// Key must be hashable/equality comparable; Value must be assignable.
template <typename Key, typename Value>
class Cache {
public:
    explicit Cache(std::size_t capacity) : capacity_(capacity) {}

    Cache(const Cache&) = delete;
    Cache& operator=(const Cache&) = delete;

    // Returns false on miss; on hit stores the value in `out` and refreshes recency.
    bool get(const Key& key, Value& out) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto slot = index_.find(key);
        if (slot == index_.end()) return false;
        items_.splice(items_.begin(), items_, slot->second);
        out = slot->second->second;
        return true;
    }

    std::optional<Value> get(const Key& key) {
        Value out{};
        if (!get(key, out)) return std::nullopt;
        return out;
    }

    // Inserts or updates; refreshes recency; evicts LRU entries until within capacity.
    void put(const Key& key, const Value& value) {
        if (capacity_ == 0) return;
        std::lock_guard<std::mutex> lock(mutex_);
        auto slot = index_.find(key);
        if (slot != index_.end()) {
            slot->second->second = value;
            items_.splice(items_.begin(), items_, slot->second);
            return;
        }
        items_.emplace_front(key, value);
        index_.emplace(key, items_.begin());
        while (items_.size() > capacity_) {
            index_.erase(items_.back().first);
            items_.pop_back();
        }
    }

    // Returns true and removes the entry if the key was present.
    bool erase(const Key& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto slot = index_.find(key);
        if (slot == index_.end()) return false;
        items_.erase(slot->second);
        index_.erase(slot);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return items_.size();
    }

    bool empty() const { return size() == 0; }

    // Keys from most- to least-recently-used (test/inspection helper).
    std::vector<Key> order() const {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<Key> keys;
        keys.reserve(items_.size());
        for (const auto& entry : items_) keys.push_back(entry.first);
        return keys;
    }

private:
    using List = std::list<std::pair<Key, Value>>;
    using Iter = List::iterator;

    std::size_t capacity_;
    mutable std::mutex mutex_;
    List items_;                                  // front == most recently used
    std::unordered_map<Key, Iter> index_;         // key -> node
};

}  // namespace lru

using IntCache = lru::Cache<int, int>;

static void testEvictionOrder() {
    IntCache cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.size() == 3);
    int value = 0;
    assert(cache.get(1, value) && value == 10);
    assert(cache.order() == std::vector<int>{1, 3, 2});
    cache.put(4, 40);                              // evicts 2, the LRU entry
    assert(!cache.get(2, value));
    assert(cache.get(3, value) && value == 30);
    assert(cache.get(4, value) && value == 40);
    assert(cache.size() == 3);
    assert(cache.order() == std::vector<int>{4, 3, 1});
    assert(*cache.get(4) == 40 && !cache.get(2).has_value());
}

static void testUpdateExistingKey() {
    IntCache cache(2);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(1, 11);                              // update in place, no eviction
    assert(cache.size() == 2);
    int value = 0;
    assert(cache.get(1, value) && value == 11);
    assert(cache.order() == std::vector<int>{1, 2});
    cache.put(3, 30);                              // 2 is now LRU
    assert(!cache.get(2, value) && cache.size() == 2);
    assert(cache.get(1, value) && value == 11);
}

static void testErase() {
    IntCache cache(3);
    cache.put(1, 1);
    cache.put(2, 2);
    cache.put(3, 3);
    int value = 0;
    assert(cache.get(1, value) && value == 1);
    assert(!cache.erase(99));
    assert(cache.erase(1));
    assert(!cache.get(1, value));
    assert(cache.size() == 2);
    assert(cache.order() == std::vector<int>{3, 2});
    cache.put(4, 4);                               // evicts 2
    assert(cache.order() == std::vector<int>{4, 3} && !cache.erase(2));
    assert(cache.empty() == false);

    lru::Cache<int, int> zero(0);                  // zero capacity stores nothing
    zero.put(1, 1);
    assert(zero.size() == 0 && zero.empty() && !zero.get(1, value));
}

static void testConcurrentAccess() {
    constexpr std::size_t kCapacity = 64;
    constexpr int kThreads = 4;
    constexpr int kIterations = 5000;
    IntCache cache(kCapacity);
    std::vector<std::thread> workers;
    workers.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t) {
        workers.emplace_back([&cache, t] {
            int sink = 0;
            for (int i = 0; i < kIterations; ++i) {
                const int key = t * 100000 + i;    // disjoint key ranges per thread
                cache.put(key, i);
                cache.get(key - 1, sink);          // hits and misses both
                if (i % 7 == 0) cache.erase(key);
                if (i % 250 == 0) cache.order();
            }
        });
    }
    for (auto& worker : workers) worker.join();
    assert(cache.size() == kCapacity);             // capacity invariant held throughout

    int value = 0;
    cache.put(7, 77);
    assert(cache.get(7, value) && value == 77);
    assert(cache.size() == kCapacity);
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrentAccess();
    return 0;
}
