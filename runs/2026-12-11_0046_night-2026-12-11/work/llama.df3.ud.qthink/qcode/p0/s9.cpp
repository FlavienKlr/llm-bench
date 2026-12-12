#include <cassert>
#include <cstddef>
#include <iostream>
#include <list>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Thread-safe LRU cache. items_ front == most recently used, back == eviction
// candidate. index_ maps every key to its position in items_.
template <typename Key, typename Value>
class LRUCache {
    using Entry = std::pair<Key, Value>;
    using List = std::list<Entry>;
    using Index = std::unordered_map<Key, typename List::iterator>;

public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {
        if (capacity == 0) throw std::invalid_argument("LRUCache: capacity must be >= 1");
    }
    LRUCache(const LRUCache&) = delete;
    LRUCache& operator=(const LRUCache&) = delete;

    // Returns the value and refreshes recency; nullopt on a miss.
    std::optional<Value> get(const Key& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return std::nullopt;
        items_.splice(items_.begin(), items_, it->second);  // promote to MRU
        return it->second->second;
    }

    // Inserts or updates; evicts the least recently used key if full.
    void put(const Key& key, const Value& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (auto it = index_.find(key); it != index_.end()) {
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        if (index_.size() >= capacity_) evictOldest();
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

    std::size_t size() const { std::lock_guard<std::mutex> l(mutex_); return index_.size(); }
    std::size_t capacity() const { return capacity_; }
    std::vector<Key> keysLRUOrder() const {  // least recently used first
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<Key> out;
        out.reserve(items_.size());
        for (auto it = items_.rbegin(); it != items_.rend(); ++it) out.push_back(it->first);
        return out;
    }

private:
    void evictOldest() {  // caller holds the lock
        if (items_.empty()) return;
        index_.erase(items_.back().first);
        items_.pop_back();
    }

    mutable std::mutex mutex_;
    std::size_t capacity_;
    List items_;
    Index index_;
};

static void testMissAndPut() {
    LRUCache<int, std::string> c(2);
    assert(!c.get(7).has_value());
    c.put(1, "one");
    assert(c.get(1).value() == "one");
    c.put(2, "two");
    assert(c.size() == 2 && c.capacity() == 2 && !c.get(7).has_value());
}

static void testEvictionOrder() {
    LRUCache<int, int> c(3);
    c.put(1, 10); c.put(2, 20); c.put(3, 30);
    assert(c.get(1).value() == 10);   // 1 becomes most recent
    c.put(4, 40);                     // evicts key 2 (least recent)
    assert(!c.get(2).has_value() && c.size() == 3);
    assert(c.get(1).value() == 10 && c.get(3).value() == 30 && c.get(4).value() == 40);
    assert((c.keysLRUOrder() == std::vector<int>{3, 1, 4}));
    c.put(5, 50);                     // now 3 is LRU
    assert(!c.get(3).has_value() && c.get(5).value() == 50);
}

static void testUpdateExistingKey() {
    LRUCache<int, int> c(2);
    c.put(1, 1); c.put(2, 2);
    c.put(1, 11);                     // update reuses the slot and refreshes recency
    assert(c.size() == 2 && c.get(1).value() == 11);
    c.put(3, 3);                      // must evict 2, never 1
    assert(!c.get(2).has_value() && c.get(1).value() == 11 && c.get(3).value() == 3);
}

static void testCapacityOne() {
    LRUCache<int, int> c(1);
    c.put(1, 1); c.put(2, 2);
    assert(c.size() == 1 && !c.get(1).has_value() && c.get(2).value() == 2);
}

static void testErase() {
    LRUCache<int, int> c(3);
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    assert(!c.erase(99) && c.erase(1));   // erases the LRU entry
    assert(!c.get(1).has_value() && !c.erase(1) && c.size() == 2);
    c.put(4, 4);                          // a slot freed up, so nothing is evicted
    assert((c.keysLRUOrder() == std::vector<int>{2, 3, 4}));
    assert(c.get(2).value() == 2 && c.get(3).value() == 3 && c.get(4).value() == 4);
}

static void testConcurrentDisjointKeys() {
    constexpr int kThreads = 4, kPer = 2500, kTotal = kThreads * kPer;
    LRUCache<int, int> c(kTotal);
    std::vector<std::thread> pool;
    for (int t = 0; t < kThreads; ++t) pool.emplace_back([&c, t] {
        const int base = t * kPer;
        for (int i = 0; i < kPer; ++i) {
            c.put(base + i, base + i);
            if (i % 37 == 0) { auto v = c.get(base + i); assert(v.value() == base + i); }
            c.get(base + kPer / 2);   // concurrent read of another region
        }
    });
    for (auto& th : pool) th.join();
    assert(c.size() == kTotal);
    for (int k = 0; k < kTotal; ++k) assert(c.get(k).value() == k);
}

static void testConcurrentSmallCacheStress() {
    constexpr int kThreads = 4, kIters = 5000, kCap = 100;
    LRUCache<int, int> c(kCap);
    std::vector<std::thread> pool;
    for (int t = 0; t < kThreads; ++t) pool.emplace_back([&c, t] {
        for (int i = 0; i < kIters; ++i) {
            const int key = (t * kIters + i) % 1000;
            c.put(key, key * 10 + t);
            c.get(key);
            if (i % 7 == 0) c.erase(key);
            assert(c.size() <= kCap);
        }
    });
    for (auto& th : pool) th.join();
    assert(c.size() <= kCap && c.size() > 0);
}

int main() {
    testMissAndPut();
    testEvictionOrder();
    testUpdateExistingKey();
    testCapacityOne();
    testErase();
    testConcurrentDisjointKeys();
    testConcurrentSmallCacheStress();
    bool rejected = false;
    try { LRUCache<int, int> bad(0); } catch (const std::invalid_argument&) { rejected = true; }
    assert(rejected);
    std::cout << "all LRU cache tests passed\n";
    return 0;
}
