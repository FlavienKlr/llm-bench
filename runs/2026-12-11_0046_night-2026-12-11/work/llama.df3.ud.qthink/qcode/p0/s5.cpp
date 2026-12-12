#include <cassert>
#include <list>
#include <mutex>
#include <random>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Thread-safe LRU cache. order_ front = most recently used, back = eviction candidate.
template <typename K, typename V>
class LRUCache {
public:
    using List = std::list<std::pair<K, V>>;
    using Iter = typename List::iterator;

    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {
        assert(capacity_ >= 1);
    }

    // Copies value into out and returns true if found; promotes key to most-recently-used.
    bool get(const K& key, V& out) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.splice(order_.begin(), order_, it->second); // iterators stay valid across splice
        out = it->second->second;
        return true;
    }

    // Inserts or updates a key; evicts least-recently-used entry if capacity is exceeded.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        order_.push_front({key, value});
        map_[key] = order_.begin();
        if (map_.size() > capacity_) {
            map_.erase(order_.back().first);
            order_.pop_back();
        }
    }

    // Removes a key if present; returns true when something was erased.
    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.size();
    }

private:
    mutable std::mutex mutex_;
    std::size_t capacity_;
    List order_;
    std::unordered_map<K, Iter> map_;
};

static void testEvictionOrder() {
    LRUCache<int, int> c(3);
    c.put(1, 100); c.put(2, 200); c.put(3, 300);
    int v = 0;
    assert(c.get(1, v) && v == 100);          // 1 becomes MRU -> 2 is now LRU
    c.put(4, 400);                            // evicts 2
    assert(c.size() == 3);
    assert(!c.get(2, v));
    assert(c.get(1, v) && v == 100);
    assert(c.get(3, v) && v == 300);
    assert(c.get(4, v) && v == 400);
    c.put(5, 500);                            // evicts LRU (3)
    assert(!c.get(3, v) && c.get(4, v) && c.get(1, v));
}

static void testUpdateExistingKey() {
    LRUCache<std::string, int> c(2);
    c.put("a", 1); c.put("b", 2);
    int v = 0;
    assert(c.get("a", v) && v == 1);
    c.put("a", 42);                           // update: no growth, "a" becomes MRU
    assert(c.size() == 2);
    c.put("c", 3);                            // evicts "b", not "a"
    assert(!c.get("b", v));
    assert(c.get("a", v) && v == 42);
    assert(c.get("c", v) && v == 3);
    assert(c.size() == 2);
}

static void testErase() {
    LRUCache<int, int> c(2);
    c.put(1, 1); c.put(2, 2);
    int v = 0;
    assert(c.erase(1));
    assert(!c.erase(1));                      // already gone
    assert(!c.erase(99));                     // never present
    assert(!c.get(1, v) && c.get(2, v));
    c.put(3, 3);                              // room freed by erase, no eviction
    assert(c.size() == 2);
    assert(c.get(2, v) && v == 2 && c.get(3, v));
}

static void testConcurrentAccess() {
    LRUCache<int, int> cache(64);
    constexpr int kKeys = 16, kOps = 20000;
    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t) {
        threads.emplace_back([&cache, t] {
            std::mt19937 rng(1234 + t);
            std::uniform_int_distribution<int> key(0, kKeys - 1), op(0, 9);
            int v = 0;
            for (int i = 0; i < kOps; ++i) {
                int k = key(rng), o = op(rng);
                if (o < 6)       cache.put(k, k * 1000 + t);
                else if (o < 9)  (void)cache.get(k, v);
                else             (void)cache.erase(k);
            }
        });
    }
    for (auto& th : threads) th.join();
    assert(cache.size() <= 64);               // capacity invariant held under concurrency
    int v = 0;
    for (int k = 0; k < kKeys; ++k) {
        if (cache.get(k, v)) {                // if present, value must be a legal one
            assert(v >= 0 && v < kKeys * 1000 + 4);
            assert(v % 1000 == k);
        }
    }
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrentAccess();
    return 0;
}
