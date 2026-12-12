// Thread-safe LRU cache (C++17) with unit tests.
// Build: g++ -std=c++17 -pthread -O2 lru_cache.cpp
#include <cassert>
#include <atomic>
#include <cstddef>
#include <iostream>
#include <list>
#include <mutex>
#include <optional>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Fixed-capacity cache. _order.front() is the most recently used entry,
// _order.back() is the eviction candidate. Every public method locks _mutex.
template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : _capacity(capacity) { assert(capacity > 0); }
    LRUCache(const LRUCache&) = delete;
    LRUCache& operator=(const LRUCache&) = delete;

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(_mutex);
        auto it = _index.find(key);
        if (it == _index.end()) return std::nullopt;
        _order.splice(_order.begin(), _order, it->second);  // mark as MRU
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(_mutex);
        auto it = _index.find(key);
        if (it != _index.end()) {                            // update in place
            it->second->second = value;
            _order.splice(_order.begin(), _order, it->second);
            return;
        }
        if (_order.size() >= _capacity) {                    // evict LRU
            _index.erase(_order.back().first);
            _order.pop_back();
        }
        _order.push_front(Node{key, value});
        _index.emplace(key, _order.begin());
    }

    bool erase(const K& key) {                               // true if removed
        std::lock_guard<std::mutex> lock(_mutex);
        auto it = _index.find(key);
        if (it == _index.end()) return false;
        _order.erase(it->second);
        _index.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _index.size();
    }

private:
    using Node = std::pair<K, V>;
    std::size_t _capacity;
    mutable std::mutex _mutex;
    std::list<Node> _order;
    std::unordered_map<K, typename std::list<Node>::iterator> _index;
};

static void testGetPutAndEvictionOrder() {
    LRUCache<int, int> c(3);
    assert(!c.get(404).has_value());                         // miss
    c.put(1, 100);
    c.put(2, 200);
    c.put(3, 300);
    assert(c.size() == 3);
    assert(c.get(1).value() == 100);                         // LRU order: 3,2,1
    assert(c.get(2).value() == 200);
    c.put(4, 400);                                           // evicts 3
    assert(!c.get(3).has_value());
    assert(c.get(4).value() == 400);
    assert(c.get(2).value() == 200);
    assert(c.get(1).value() == 100);
    c.put(5, 500);                                           // evicts 2
    assert(!c.get(2).has_value());
    assert(c.get(1).value() == 100 && c.get(4).value() == 400 && c.get(5).value() == 500);
    assert(c.size() == 3);
}

static void testUpdateExistingKey() {
    LRUCache<int, int> c(2);
    c.put(1, 10);
    c.put(2, 20);
    c.put(1, 11);                                            // update, no eviction; 1 becomes MRU
    assert(c.size() == 2);
    assert(c.get(1).value() == 11);
    c.put(3, 30);                                            // evicts 2, not 1
    assert(!c.get(2).has_value());
    assert(c.get(1).value() == 11 && c.get(3).value() == 30);
    assert(c.size() == 2);
}

static void testEraseFreesSlot() {
    LRUCache<int, int> c(3);
    c.put(1, 1);
    c.put(2, 2);
    c.put(3, 3);
    assert(!c.erase(99));                                    // missing key
    assert(c.erase(2));
    assert(!c.get(2).has_value());
    assert(!c.erase(2));                                     // idempotent
    assert(c.size() == 2);
    c.put(4, 4);                                             // no eviction needed
    assert(c.get(1).value() == 1 && c.get(3).value() == 3 && c.get(4).value() == 4);
    c.put(5, 5);                                             // evicts 1
    assert(!c.get(1).has_value());
    c.put(6, 6);                                             // evicts 3
    assert(!c.get(3).has_value());
    assert(c.get(4).value() == 4 && c.get(5).value() == 5 && c.get(6).value() == 6);
    assert(c.size() == 3);
}

static void testSingleCapacity() {
    LRUCache<int, int> c(1);
    c.put(1, 1);
    assert(c.get(1).value() == 1);
    c.put(2, 2);                                             // evicts 1 immediately
    assert(!c.get(1).has_value());
    assert(c.get(2).value() == 2 && c.size() == 1);
}

static void testConcurrentAccess() {
    constexpr std::size_t kCapacity = 64;
    constexpr int kThreads = 4;
    constexpr int kIters = 4000;
    LRUCache<int, int> cache(kCapacity);
    std::atomic<int> hits{0};
    std::vector<std::thread> workers;
    workers.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t) {
        workers.emplace_back([&cache, &hits, t] {
            for (int i = 0; i < kIters; ++i) {
                const int key = (t * 31 + i * 7) % 256;      // overlapping key space
                cache.put(key, key * 1000 + t);
                if (cache.get(key).has_value()) hits.fetch_add(1, std::memory_order_relaxed);
                cache.put(key, key * 1000 + t);              // contended update path
                if (i % 23 == 0) cache.erase(key);           // contended erase path
            }
        });
    }
    for (std::thread& w : workers) w.join();
    assert(hits.load() > 0);                                 // reads really happened
    assert(cache.size() <= kCapacity);                       // invariant held under contention
    cache.put(999, 42);                                      // cache still healthy
    assert(cache.get(999).value() == 42);
    assert(cache.size() <= kCapacity);
}

int main() {
    testGetPutAndEvictionOrder();
    testUpdateExistingKey();
    testEraseFreesSlot();
    testSingleCapacity();
    testConcurrentAccess();
    std::cout << "all tests passed\n";
    return 0;
}
