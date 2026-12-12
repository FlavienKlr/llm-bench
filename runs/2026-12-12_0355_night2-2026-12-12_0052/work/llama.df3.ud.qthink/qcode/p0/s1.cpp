// Thread-safe LRU cache (C++17). Build:
//   g++ -std=c++17 -O2 -pthread lru_cache.cpp && ./a.out
#include <cassert>
#include <cstddef>
#include <cstdio>
#include <list>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename Key, typename Value>
class LRUCache {
public:
    using Entry = std::pair<Key, Value>;
    using List = std::list<Entry>;

    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {
        assert(capacity_ > 0 && "LRUCache capacity must be positive");
    }
    LRUCache(const LRUCache&) = delete;
    LRUCache& operator=(const LRUCache&) = delete;

    // Copies the value for `key` into `out`, returns false if absent.
    // A hit promotes the entry to most-recently-used.
    bool get(const Key& key, Value& out) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        entries_.splice(entries_.begin(), entries_, it->second);
        out = it->second->second;
        return true;
    }

    // Inserts or updates `key`; evicts the least recently used entry if needed.
    void put(const Key& key, const Value& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (auto it = index_.find(key); it != index_.end()) {
            it->second->second = value;
            entries_.splice(entries_.begin(), entries_, it->second);
            return;
        }
        entries_.emplace_front(key, value);
        index_.emplace(key, entries_.begin());
        if (entries_.size() > capacity_) {
            index_.erase(entries_.back().first);
            entries_.pop_back();
        }
    }

    // Returns false when `key` is not present.
    bool erase(const Key& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        entries_.erase(it->second);
        index_.erase(it);
        return true;
    }

    // Keys ordered least- to most-recently used (test/debug aid).
    std::vector<Key> keysOldestFirst() const {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<Key> keys;
        keys.reserve(entries_.size());
        for (auto it = entries_.rbegin(); it != entries_.rend(); ++it)
            keys.push_back(it->first);
        return keys;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return entries_.size();
    }
    std::size_t capacity() const { return capacity_; }

private:
    mutable std::mutex mutex_;
    List entries_;  // front is the most recently used entry
    std::unordered_map<Key, typename List::iterator> index_;
    std::size_t capacity_;
};

namespace {

void testEvictionOrder() {
    LRUCache<std::string, int> cache(3);
    cache.put("a", 1);
    cache.put("b", 2);
    cache.put("c", 3);
    assert(cache.keysOldestFirst() == std::vector<std::string>{"a", "b", "c"});
    int v = 0;
    assert(cache.get("a", v) && v == 1);  // "a" becomes most recently used
    cache.put("d", 4);                    // overflows, so "b" is evicted
    assert(!cache.get("b", v) && cache.size() == 3);
    assert(cache.get("a", v) && v == 1);
    assert(cache.get("c", v) && v == 3);
    assert(cache.get("d", v) && v == 4);
    assert(cache.keysOldestFirst() == std::vector<std::string>{"c", "a", "d"});
    LRUCache<int, int> one(1);
    one.put(1, 100);
    one.put(2, 200);                      // evicts key 1
    assert(one.size() == 1 && !one.get(1, v) && one.get(2, v) && v == 200);
    one.put(2, 201);                      // update never evicts
    assert(one.size() == 1 && one.get(2, v) && v == 201);
}

void testUpdateExistingKey() {
    LRUCache<int, int> cache(2);
    cache.put(1, 10);
    cache.put(2, 20);
    assert(cache.keysOldestFirst() == std::vector<int>{1, 2});
    cache.put(1, 11);                     // update in place and promote
    int v = 0;
    assert(cache.size() == 2 && cache.get(1, v) && v == 11);
    assert(cache.keysOldestFirst() == std::vector<int>{2, 1});
    cache.put(3, 30);                     // key 2 is now the oldest entry
    assert(!cache.get(2, v) && cache.size() == 2);
    assert(cache.get(1, v) && v == 11 && cache.get(3, v) && v == 30);
}

void testErase() {
    LRUCache<std::string, int> cache(3);
    cache.put("x", 1);
    cache.put("y", 2);
    cache.put("z", 3);
    int v = 0;
    assert(cache.erase("y") && !cache.erase("y") && !cache.get("y", v));
    assert(cache.size() == 2);
    assert(cache.keysOldestFirst() == std::vector<std::string>{"x", "z"});
    cache.put("w", 4);                    // fits: the erase freed a slot
    assert(cache.size() == 3);
    assert(cache.keysOldestFirst() == std::vector<std::string>{"x", "z", "w"});
    assert(cache.get("x", v) && v == 1);
    assert(cache.get("z", v) && v == 3 && cache.get("w", v) && v == 4);
    cache.erase("x");                     // re-inserting lands at most recent
    cache.put("x", 5);
    assert(cache.keysOldestFirst() == std::vector<std::string>{"z", "w", "x"});
    assert(cache.erase("z") && cache.erase("w") && cache.erase("x"));
    assert(cache.size() == 0);
}

void testConcurrentAccess() {
    constexpr int kThreads = 4;
    constexpr int kKeys = 250;  // disjoint ranges: no eviction, exact result
    LRUCache<int, int> cache(kThreads * kKeys);
    std::vector<std::thread> workers;
    for (int t = 0; t < kThreads; ++t) {
        workers.emplace_back([&cache, t] {
            const int base = t * kKeys;
            for (int i = 0; i < kKeys; ++i) cache.put(base + i, base + 2 * i);
            int v = 0;
            for (int i = 0; i < kKeys; ++i)
                assert(cache.get(base + i, v) && v == base + 2 * i);
        });
    }
    for (std::thread& w : workers) w.join();
    workers.clear();
    assert(cache.size() == kThreads * kKeys);

    // Overlapping keys plus concurrent erases: stresses eviction under
    // contention (build with -fsanitize=thread for full coverage).
    LRUCache<int, int> contested(8);
    for (int t = 0; t < kThreads; ++t) {
        workers.emplace_back([&contested, t] {
            int v = 0;
            for (int i = 0; i < 20000; ++i) {
                contested.put(i % 32, t);
                contested.get((i + 1) % 32, v);
                contested.erase((i + 2) % 32);
                assert(contested.size() <= contested.capacity());
            }
        });
    }
    for (std::thread& w : workers) w.join();
    assert(contested.size() <= contested.capacity());
}

}  // namespace

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrentAccess();
    std::printf("All LRU cache tests passed.\n");
    return 0;
}
