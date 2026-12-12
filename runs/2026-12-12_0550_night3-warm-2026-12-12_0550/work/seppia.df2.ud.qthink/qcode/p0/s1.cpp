#include <cassert>
#include <cstddef>
#include <iostream>
#include <list>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Thread-safe LRU cache: O(1) get/put/erase via list + hash map.
template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {
        assert(capacity > 0);
    }

    LRUCache(const LRUCache&) = delete;
    LRUCache& operator=(const LRUCache&) = delete;

    // Returns false if key is absent; otherwise writes value to `out`
    // and marks the entry as most recently used.
    bool get(const K& key, V& out) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.splice(items_.begin(), items_, it->second); // move-to-front
        out = it->second->second;
        return true;
    }

    // Inserts or updates; evicts the least recently used entry if over capacity.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {                 // update existing key in place
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        items_.emplace_front(key, value);       // front == most recently used
        map_.emplace(key, items_.begin());
        if (items_.size() > capacity_) {        // evict least recently used
            auto lru = std::prev(items_.end());
            map_.erase(lru->first);
            items_.pop_back();
        }
    }

    // Returns true if the key existed and was removed.
    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return items_.size();
    }

    std::size_t capacity() const { return capacity_; }

private:
    using List = std::list<std::pair<K, V>>;

    std::size_t capacity_;
    mutable std::mutex mutex_;
    List items_;  // front = most recently used, back = least recently used
    std::unordered_map<K, typename List::iterator> map_;
};

static void test_eviction_order() {
    LRUCache<int, int> cache(2);
    int v = -1;
    cache.put(1, 100);
    cache.put(2, 200);
    assert(cache.get(1, v) && v == 100);  // 1 becomes most recently used
    cache.put(3, 300);                    // evicts key 2 (least recently used)
    assert(!cache.get(2, v));
    assert(cache.get(1, v) && v == 100);
    assert(cache.get(3, v) && v == 300);
    assert(cache.size() == 2);

    // Update changes eviction order: after updating 1, key 3 becomes LRU.
    cache.put(1, 111);   // update existing key, no growth
    cache.put(2, 222);   // evicts 3
    assert(!cache.get(3, v));
    assert(cache.get(1, v) && v == 111);
    assert(cache.get(2, v) && v == 222);
}

static void test_update_existing() {
    LRUCache<std::string, int> cache(3);
    int v = 0;
    cache.put("a", 1);
    cache.put("b", 2);
    cache.put("a", 42);          // update existing key
    assert(cache.get("a", v) && v == 42);
    assert(cache.size() == 2);   // size must not grow on update
    cache.put("c", 3);
    cache.put("d", 4);           // evicts "b" (least recently used)
    assert(!cache.get("b", v));
    assert(cache.get("a", v) && v == 42);
    assert(cache.get("c", v) && v == 3);
    assert(cache.get("d", v) && v == 4);
}

static void test_erase() {
    LRUCache<int, int> cache(3);
    int v = 0;
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.size() == 3);
    assert(cache.erase(2));      // true for an existing key
    assert(!cache.erase(2));     // false after removal
    assert(!cache.get(2, v));
    assert(cache.size() == 2);
    assert(cache.get(1, v) && v == 10);
    assert(cache.get(3, v) && v == 30);

    // Eviction still works correctly after erase operations.
    cache.put(4, 40);
    assert(cache.get(3, v) && v == 30);  // 3 becomes most recently used
    cache.put(5, 50);                    // evicts 1
    assert(!cache.get(1, v));
    assert(cache.size() == 3);
}

static void test_concurrent() {
    LRUCache<int, int> cache(100);
    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t) {
        threads.emplace_back([&cache, t] {
            for (int i = 0; i < 1000; ++i) {
                const int key = t * 1000 + i;  // disjoint key space per thread
                cache.put(key, i);
                int v = -1;
                (void)cache.get(key, v);
                if (i % 3 == 0) cache.erase(key);
            }
        });
    }
    for (auto& th : threads) th.join();

    // Invariants after concurrent churn.
    assert(cache.size() <= cache.capacity());
    for (int t = 0; t < 4; ++t) {
        const int key = t * 1000 + 999;  // last write each thread performed
        int v = -1;
        if (cache.get(key, v)) assert(v == 999);
    }
}

int main() {
    test_eviction_order();
    test_update_existing();
    test_erase();
    test_concurrent();
    std::cout << "All tests passed.\n";
    return 0;
}
