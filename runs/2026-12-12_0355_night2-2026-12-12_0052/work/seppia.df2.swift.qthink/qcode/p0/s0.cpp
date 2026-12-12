// Thread-safe LRU cache in C++17.
// Build: g++ -std=c++17 -O2 -pthread lru_cache.cpp -o lru_cache && ./lru_cache
#include <cassert>
#include <atomic>
#include <cstddef>
#include <list>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename Key, typename Value>
class LruCache {
public:
    explicit LruCache(std::size_t capacity) : capacity_(capacity) {
        if (capacity_ == 0) throw std::invalid_argument("LruCache: capacity must be > 0");
    }
    LruCache(const LruCache&) = delete;
    LruCache& operator=(const LruCache&) = delete;

    // Returns true and writes the value into `out` on a hit (key becomes most-recently-used).
    bool get(const Key& key, Value& out) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        entries_.splice(entries_.begin(), entries_, it->second);
        out = it->second->second;
        return true;
    }

    // Inserts or updates a key (update also marks it most-recently-used) and evicts LRU over capacity.
    void put(const Key& key, const Value& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (auto it = index_.find(key); it != index_.end()) {
            it->second->second = value;
            entries_.splice(entries_.begin(), entries_, it->second);
            return;
        }
        entries_.emplace_front(key, value);
        index_.emplace(key, entries_.begin());
        if (entries_.size() > capacity_) {  // drop least-recently-used entry (back)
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
    std::size_t capacity() const noexcept { return capacity_; }

    // Test/debug helper: keys ordered most-recently-used first.
    std::vector<Key> keysMruToFront() const {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<Key> keys;
        keys.reserve(entries_.size());
        for (const auto& entry : entries_) keys.push_back(entry.first);
        return keys;
    }

private:
    using Entry = std::pair<Key, Value>;
    std::list<Entry> entries_;  // front == most recently used
    std::unordered_map<Key, typename std::list<Entry>::iterator> index_;
    std::size_t capacity_;
    mutable std::mutex mutex_;
};

static bool throwsInvalidArgument() {
    try {
        LruCache<int, int> bad(0);
    } catch (const std::invalid_argument&) {
        return true;
    } catch (...) {
        return false;
    }
    return false;
}

static void testEvictionOrder() {
    LruCache<int, std::string> cache(3);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");
    assert(cache.keysMruToFront() == std::vector<int>({3, 2, 1}));
    std::string value;
    assert(cache.get(1, value) && value == "one");           // 1 becomes MRU
    assert(cache.keysMruToFront() == std::vector<int>({1, 3, 2}));
    cache.put(4, "four");                                    // evicts LRU key 2
    assert(cache.size() == 3);
    assert(!cache.get(2, value));
    assert(cache.keysMruToFront() == std::vector<int>({4, 1, 3}));
    cache.put(5, "five");                                    // evicts LRU key 3
    assert(cache.get(1, value) && cache.get(4, value) && cache.get(5, value));
    assert(!cache.get(3, value));
    assert(throwsInvalidArgument());
}

static void testUpdateExistingKey() {
    LruCache<std::string, int> cache(2);
    cache.put("a", 1);
    cache.put("b", 2);
    cache.put("a", 42);                                      // update, no growth
    assert(cache.size() == 2);
    int value = 0;
    assert(cache.get("a", value) && value == 42);
    assert(cache.keysMruToFront() == std::vector<std::string>({"a", "b"}));
    cache.put("c", 3);                                       // now "b" is LRU
    assert(!cache.get("b", value));
    assert(cache.get("c", value) && cache.get("a", value));
}

static void testErase() {
    LruCache<int, int> cache(3);
    for (int i = 1; i <= 3; ++i) cache.put(i, i * 100);
    assert(cache.erase(2) && cache.size() == 2);
    int value = 0;
    assert(!cache.get(2, value));
    assert(!cache.erase(2));                                 // erasing twice is a miss
    cache.put(2, 222);                                       // erased key is re-insertable
    assert(cache.size() == 3 && cache.get(2, value) && value == 222);
}

static void testConcurrentAccess() {
    constexpr std::size_t kCapacity = 100;
    constexpr int kThreads = 4;
    constexpr int kIterations = 5000;
    LruCache<int, int> cache(kCapacity);
    std::vector<std::atomic<long long>> hits(kThreads), misses(kThreads);
    std::vector<std::thread> workers;
    for (int t = 0; t < kThreads; ++t) {
        workers.emplace_back([&cache, t, &hits, &misses] {
            for (int i = 0; i < kIterations; ++i) {
                const int key = (t * 7 + i) % (kThreads * 40);  // overlapping key space
                if (i % 3 == 0) {
                    cache.put(key, key * 10 + t);
                } else if (i % 3 == 1) {
                    int value = 0;
                    if (cache.get(key, value)) hits[t].fetch_add(1);
                    else misses[t].fetch_add(1);
                } else {
                    cache.erase(key);
                }
            }
        });
    }
    for (auto& worker : workers) worker.join();

    assert(cache.size() <= kCapacity);
    auto keys = cache.keysMruToFront();
    assert(keys.size() == cache.size());
    std::vector<int> sorted = keys;
    std::sort(sorted.begin(), sorted.end());
    assert(std::unique(sorted.begin(), sorted.end()) == sorted.end());  // no duplicate keys
    long long expectedGets = 0;
    for (int i = 0; i < kIterations; ++i) expectedGets += (i % 3 == 1) ? 1 : 0;
    long long total = 0;
    for (int t = 0; t < kThreads; ++t) total += hits[t].load() + misses[t].load();
    assert(total == expectedGets * kThreads);
    int value = 0;
    assert(cache.get(0, value) || cache.get(1, value));  // still functional after contention
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrentAccess();
    return 0;
}
