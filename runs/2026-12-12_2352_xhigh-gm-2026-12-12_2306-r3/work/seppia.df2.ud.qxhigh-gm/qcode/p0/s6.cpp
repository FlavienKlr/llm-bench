// Thread-safe LRU cache template (C++17) + unit tests.
// Build: g++ -std=c++17 -pthread -O2 lru.cpp
#include <cassert>
#include <cstddef>
#include <iostream>
#include <list>
#include <mutex>
#include <optional>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Fixed-capacity LRU cache; every public member is safe to call concurrently.
template <typename Key, typename Value>
class LRUCache {
public:
    using Item = std::pair<Key, Value>;

    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    LRUCache(const LRUCache&) = delete;
    LRUCache& operator=(const LRUCache&) = delete;

    // A hit returns the value and refreshes key; a miss returns nullopt.
    std::optional<Value> get(const Key& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = index_.find(key);
        if (it == index_.end()) return std::nullopt;
        items_.splice(items_.end(), items_, it->second);  // iterator stays valid
        return it->second->second;
    }

    // Insert or update key; if the cache is full the least-recently-used
    // entry is dropped. A zero-capacity cache stores nothing.
    void put(const Key& key, const Value& value) {
        if (capacity_ == 0) return;
        std::lock_guard<std::mutex> lock(mtx_);
        if (auto it = index_.find(key); it != index_.end()) {
            it->second->second = value;                    // update in place
            items_.splice(items_.end(), items_, it->second);
            return;
        }
        if (items_.size() >= capacity_) {
            index_.erase(items_.front().first);            // evict LRU at front
            items_.pop_front();
        }
        items_.push_back(Item(key, value));
        index_.emplace(key, std::prev(items_.end()));
    }

    // True if key was present and is now removed.
    bool erase(const Key& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        items_.erase(it->second);
        index_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mtx_);
        return items_.size();
    }
    std::size_t capacity() const { return capacity_; }

    // Keys ordered least- to most-recently used (makes eviction order testable).
    std::vector<Key> keysLRUtoMRU() const {
        std::lock_guard<std::mutex> lock(mtx_);
        std::vector<Key> keys;
        keys.reserve(items_.size());
        for (const Item& item : items_) keys.push_back(item.first);
        return keys;
    }

private:
    std::size_t capacity_;
    mutable std::mutex mtx_;   // guards every member below
    std::list<Item> items_;    // front = least recently used, back = MRU
    std::unordered_map<Key, std::list<Item>::iterator> index_;
};

static void testEvictionOrder() {
    LRUCache<int, std::string> c(3);
    c.put(1, "one");
    c.put(2, "two");
    c.put(3, "three");
    assert(c.size() == 3);
    assert(*c.get(1) == "one");                            // 1 becomes MRU
    assert(c.keysLRUtoMRU() == (std::vector<int>{2, 3, 1}));
    c.put(4, "four");                                      // full -> evict 2
    assert(!c.get(2).has_value());
    assert(c.keysLRUtoMRU() == (std::vector<int>{3, 1, 4}));
    assert(*c.get(3) == "three");                          // 3 becomes MRU
    c.put(5, "five");                                      // full -> evict 1
    assert(!c.get(1).has_value());
    assert(c.keysLRUtoMRU() == (std::vector<int>{4, 3, 5}));
    c.put(4, "FOUR");                                      // overwrite: no evict
    assert(c.size() == 3 && *c.get(4) == "FOUR");
    assert(c.keysLRUtoMRU() == (std::vector<int>{3, 5, 4}));
}

static void testUpdateExistingKey() {
    LRUCache<int, int> c(2);
    c.put(10, 100);
    c.put(20, 200);
    c.put(10, 111);            // update: size unchanged, 10 becomes MRU
    assert(c.size() == 2);
    assert(c.keysLRUtoMRU() == (std::vector<int>{20, 10}));
    c.put(30, 300);            // evicts LRU key 20
    assert(!c.get(20).has_value());
    assert(*c.get(10) == 111 && *c.get(30) == 300);
}

static void testErase() {
    LRUCache<int, int> c(3);
    c.put(1, 1);
    c.put(2, 2);
    c.put(3, 3);
    assert(c.erase(2));                                    // present -> removed
    assert(!c.get(2).has_value() && c.size() == 2);
    assert(!c.erase(2) && !c.erase(999));                  // double erase / miss
    c.put(4, 4);
    assert(c.keysLRUtoMRU() == (std::vector<int>{1, 3, 4}));
    c.put(5, 5);                                           // evicts 1
    assert(!c.get(1).has_value());
    assert(c.keysLRUtoMRU() == (std::vector<int>{3, 4, 5}));
    assert(c.erase(3) && c.erase(4) && c.erase(5));
    assert(c.size() == 0 && !c.get(3).has_value());
}

static void testZeroCapacity() {
    LRUCache<int, int> c(0);
    c.put(1, 1);
    assert(c.size() == 0 && !c.get(1).has_value());
    assert(!c.erase(1));
}

static void testConcurrentAccess() {
    constexpr int kKeys = 500;
    LRUCache<int, int> cache(64);
    std::vector<std::thread> threads;
    threads.reserve(4);
    for (int t = 0; t < 4; ++t) {
        threads.emplace_back([&cache, t] {
            for (int i = 0; i < 20000; ++i) {
                const int key = (t * 7919 + i * 31) % kKeys;
                cache.put(key, key * 2);
                const auto value = cache.get(key);         // may race-evict
                assert(!value.has_value() || *value == key * 2);
                if (i % 5 == 0) cache.erase((key + 1) % kKeys);
                assert(cache.size() <= cache.capacity());
            }
        });
    }
    for (std::thread& th : threads) th.join();
    assert(cache.size() <= cache.capacity());
    for (int key = 0; key < kKeys; ++key) {                // values stay sane
        const auto value = cache.get(key);
        assert(!value.has_value() || *value == key * 2);
    }
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testZeroCapacity();
    testConcurrentAccess();
    std::cout << "all LRU cache tests passed\n";
    return 0;
}
