#include <cassert>
#include <cstdio>
#include <list>
#include <mutex>
#include <optional>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Thread-safe LRU cache: front of list_ = most recently used, back = least.
template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    // Returns cached value or nullopt; refreshes recency of the key.
    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        items_.splice(items_.begin(), items_, it->second); // move to MRU
        return it->second->second;
    }

    bool contains(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        return map_.find(key) != map_.end();
    }

    void put(K key, V value) {
        std::lock_guard<std::mutex> lock(mtx_);
        if (auto it = map_.find(key); it != map_.end()) { // update in place
            it->second->second = std::move(value);
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        if (capacity_ == 0) return; // zero capacity: never store
        if (items_.size() == capacity_) { // evict LRU (back)
            map_.erase(items_.back().first);
            items_.pop_back();
        }
        items_.emplace_front(std::move(key), std::move(value));
        map_[items_.front().first] = items_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mtx_);
        return map_.size();
    }

    std::size_t capacity() const { return capacity_; }

private:
    mutable std::mutex mtx_;
    std::size_t capacity_;
    std::list<std::pair<K, V>> items_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

static void testEvictionOrder() {
    LRUCache<int, std::string> c(3);
    c.put(1, "one"); c.put(2, "two"); c.put(3, "three"); // [3,2,1] MRU->LRU
    assert(c.get(1).value() == "one");                   // [1,3,2]: 2 is LRU
    c.put(4, "four");                                    // evicts 2 -> [4,1,3]
    assert(!c.contains(2));
    assert(c.size() == 3);
    assert(c.get(3).value() == "three");                 // [3,4,1]
    assert(c.get(4).value() == "four");                  // [4,3,1]
    c.put(5, "five");                                    // evicts 1 -> [5,4,3]
    assert(!c.contains(1) && c.contains(3));
    assert(c.contains(4) && c.contains(5));
    assert(!c.get(42).has_value());                      // miss
    assert(c.size() == 3);
}

static void testUpdateExistingKey() {
    LRUCache<int, int> c(2);
    c.put(1, 10);
    c.put(2, 20);
    c.put(1, 11);          // update: no eviction, 1 becomes MRU
    assert(c.size() == 2);
    assert(c.get(1).value() == 11);
    c.put(3, 30);          // evicts 2 (LRU), not 1
    assert(!c.contains(2) && c.get(1).value() == 11);
    assert(c.get(3).value() == 30);
}

static void testErase() {
    LRUCache<int, int> c(3);
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    assert(c.erase(2));
    assert(!c.contains(2) && c.size() == 2);
    assert(!c.erase(2));   // double erase fails
    assert(!c.erase(99));  // missing key fails
    c.put(4, 4);
    assert(c.contains(1) && c.contains(3) && c.contains(4));
    assert(c.erase(4) && c.size() == 2);
}

static void testZeroCapacity() {
    LRUCache<int, int> c(0);
    c.put(1, 1);
    assert(!c.contains(1) && !c.get(1).has_value());
    assert(!c.erase(1) && c.size() == 0);
}

static void testConcurrentAccess() {
    LRUCache<int, int> cache(100);
    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t) {
        threads.emplace_back([&cache, t] {
            for (int i = 0; i < 5000; ++i) {
                int key = (t * 5000 + i) % 300;  // overlapping key space
                cache.put(key, key * 2);
                cache.get(key);
                if (i % 3 == 0) cache.erase(key);
                assert(cache.size() <= cache.capacity());
                auto v = cache.get(key);
                if (v) assert(v.value() == key * 2);
            }
        });
    }
    for (auto& th : threads) th.join();
    assert(cache.size() <= cache.capacity());
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testZeroCapacity();
    testConcurrentAccess();
    std::puts("All tests passed.");
}
