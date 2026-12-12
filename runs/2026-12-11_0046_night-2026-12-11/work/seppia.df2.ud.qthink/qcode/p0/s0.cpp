// Thread-safe LRU cache (C++17): get / put / erase, capacity-based eviction,
// plus self-contained unit tests including concurrent access from 4 threads.
//
// Build & run: g++ -std=c++17 -O2 -pthread lru_cache.cpp -o lru_cache && ./lru_cache

#include <algorithm>      // std::prev
#include <atomic>
#include <cassert>
#include <cstdio>
#include <cstddef>
#include <list>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Fixed-capacity LRU cache. Every public method takes the same mutex, so an
// instance can be shared freely across threads.
template <typename Key, typename Value>
class LRUCache {
  public:
    using Entry    = std::pair<Key, Value>;
    using List     = std::list<Entry>;
    using Iterator = typename List::iterator;

    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    LRUCache(const LRUCache&)            = delete;
    LRUCache& operator=(const LRUCache&) = delete;

    // True + stores value if present; the entry becomes most recently used.
    bool get(const Key& key, Value& out) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        if (it->second != items_.begin())
            items_.splice(items_.begin(), items_, it->second);  // iterators survive splice
        out = it->second->second;
        return true;
    }

    // Inserts or updates; evicts the least recently used entry when full.
    void put(const Key& key, const Value& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (capacity_ == 0) return;                              // zero capacity stores nothing
        if (auto it = index_.find(key); it != index_.end()) {
            it->second->second = value;
            if (it->second != items_.begin())
                items_.splice(items_.begin(), items_, it->second);
            return;
        }
        if (items_.size() >= capacity_) {                        // evict LRU (list back)
            index_.erase(std::prev(items_.end())->first);
            items_.pop_back();
        }
        items_.emplace_front(key, value);
        index_.emplace(key, items_.begin());
    }

    bool erase(const Key& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        items_.erase(it->second);
        index_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return index_.size();
    }

    std::size_t capacity() const { return capacity_; }

    // Test helper: keys ordered most-recently-used first.
    std::vector<Key> orderMRUFirst() const {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<Key> out;
        out.reserve(items_.size());
        for (const Entry& e : items_) out.push_back(e.first);
        return out;
    }

  private:
    std::size_t                       capacity_;
    List                              items_;  // front = MRU, back = LRU
    std::unordered_map<Key, Iterator> index_;
    mutable std::mutex                mutex_;
};

static void testEvictionOrder() {
    LRUCache<int, std::string> cache(3);
    std::string v;
    cache.put(1, "one"); cache.put(2, "two"); cache.put(3, "three");
    assert(cache.size() == 3);
    assert(cache.get(2, v) && v == "two");   // 2 becomes MRU: 2,3,1
    cache.put(4, "four");                    // evicts 1 (LRU)
    assert(!cache.get(1, v));
    assert(cache.orderMRUFirst() == std::vector<int>({4, 2, 3}));
    cache.put(5, "five");                    // evicts 3
    assert(!cache.get(3, v) && cache.get(2, v) && cache.get(4, v));
    assert(cache.get(5, v) && v == "five" && cache.size() == 3);
}

static void testUpdateExistingKey() {
    LRUCache<int, int> cache(2);
    int v = 0;
    cache.put(1, 100); cache.put(2, 200);
    cache.put(1, 111);                       // update: no growth, 1 becomes MRU
    assert(cache.size() == 2);
    assert(cache.get(1, v) && v == 111);
    cache.put(3, 300);                       // must evict 2, not 1
    assert(!cache.get(2, v));
    assert(cache.get(1, v) && v == 111 && cache.get(3, v) && v == 300);
    assert(cache.size() == 2);
}

static void testErase() {
    LRUCache<int, int> cache(3);
    int v = 0;
    for (int k = 1; k <= 3; ++k) cache.put(k, k * 10);
    assert(cache.erase(2) && !cache.erase(2));
    assert(!cache.get(2, v) && cache.size() == 2);
    assert(cache.orderMRUFirst() == std::vector<int>({3, 1}));
    cache.put(4, 40);
    cache.put(5, 50);                        // now 1 (LRU) goes
    assert(!cache.get(1, v) && cache.get(3, v) && cache.get(4, v) && cache.get(5, v));
    cache.put(2, 22);                        // erased key re-inserts cleanly
    assert(cache.get(2, v) && v == 22 && cache.size() == 3);
}

static void testCapacityEdgeCases() {
    LRUCache<int, int> one(1);
    int v = 0;
    one.put(1, 1); one.put(2, 2);
    assert(one.size() == 1 && !one.get(1, v) && one.get(2, v) && v == 2);
    LRUCache<int, int> zero(0);
    zero.put(1, 1);
    assert(zero.size() == 0 && !zero.get(1, v) && !zero.erase(1));
}

static void testConcurrentAccess() {
    constexpr std::size_t kCapacity = 64, kKeySpace = 256;
    constexpr int kOps = 20000, kThreads = 4;
    LRUCache<int, int> cache(kCapacity);
    std::atomic<long> hits{0}, misses{0}, gets{0};
    std::vector<std::thread> workers;
    workers.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t) {
        workers.emplace_back([&, t] {
            std::mt19937 rng(0xC0FFEEu + static_cast<unsigned>(t));
            for (int i = 0; i < kOps; ++i) {
                const int key = static_cast<int>(rng() % kKeySpace);
                switch (rng() % 4) {
                    case 0: case 1: {                    // every writer stores key*1000
                        int value = -1;
                        ++gets;
                        if (cache.get(key, value)) { ++hits; assert(value == key * 1000); }
                        else ++misses;
                        break;
                    }
                    case 2: cache.put(key, key * 1000); break;
                    default: cache.erase(key); break;
                }
                assert(cache.size() <= cache.capacity());
            }
        });
    }
    for (auto& w : workers) w.join();
    assert(cache.size() <= kCapacity);
    assert(hits.load() > 0 && misses.load() > 0 && hits + misses == gets.load());
    for (int k = 0; k < static_cast<int>(kKeySpace); ++k) {
        int value = -1;
        if (cache.get(k, value)) assert(value == k * 1000);
    }
    std::printf("concurrent: %ld hits, %ld misses, %zu entries left\n",
                hits.load(), misses.load(), cache.size());
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testCapacityEdgeCases();
    testConcurrentAccess();
    std::puts("All LRU cache tests passed.");
    return 0;
}
