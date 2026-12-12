#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>

// Thread-safe LRU cache: items_ front is most recently used,
// the tail (least recently used) is evicted when over capacity.
template <typename Key, typename Value>
class LruCache {
public:
    using List = std::list<std::pair<Key, Value>>;

    explicit LruCache(std::size_t capacity) : capacity_(capacity) {
        assert(capacity_ > 0);
    }

    // Returns true and writes the value if key is present;
    // a hit makes the key most recently used.
    bool get(const Key& key, Value& out) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.splice(items_.begin(), items_, it->second);
        out = it->second->second;
        return true;
    }

    // Inserts or updates key (making it most recently used),
    // evicting the least recently used entry if over capacity.
    void put(const Key& key, const Value& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        items_.emplace_front(key, value);
        map_.emplace(key, items_.begin());
        if (items_.size() > capacity_) {
            map_.erase(items_.back().first);
            items_.pop_back();
        }
    }

    // Removes key; returns true if it was present.
    bool erase(const Key& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.size();
    }

    std::size_t capacity() const { return capacity_; }

private:
    mutable std::mutex mutex_;
    List items_;  // front = most recently used
    std::unordered_map<Key, typename List::iterator> map_;
    std::size_t capacity_;
};

static void testEvictionOrder() {
    LruCache<int, int> cache(2);
    int v = 0;
    cache.put(1, 10);
    cache.put(2, 20);
    assert(cache.get(1, v) && v == 10);  // 1 is now most recent
    cache.put(3, 30);                    // evicts 2 (least recent)
    assert(!cache.get(2, v));
    assert(cache.get(1, v) && v == 10);
    assert(cache.get(3, v) && v == 30);
    assert(cache.size() == 2);
}

static void testUpdateExistingKey() {
    LruCache<std::string, int> cache(2);
    int v = 0;
    cache.put("a", 1);
    cache.put("b", 2);
    cache.put("a", 100);   // update value + refresh recency
    assert(cache.get("a", v) && v == 100);
    cache.put("c", 3);     // evicts "b", not "a"
    assert(!cache.get("b", v));
    assert(cache.get("a", v) && v == 100);
    assert(cache.get("c", v) && v == 3);
    assert(cache.size() == 2);
}

static void testErase() {
    LruCache<int, int> cache(2);
    int v = 0;
    cache.put(1, 1);
    cache.put(2, 2);
    assert(cache.erase(2));
    assert(!cache.get(2, v));
    assert(!cache.erase(2));          // second erase of same key fails
    assert(cache.size() == 1);
    cache.put(3, 3);                  // order: [3 most recent, 1 oldest]
    cache.put(4, 4);                  // evicts 1
    assert(!cache.get(1, v));
    assert(cache.get(3, v) && v == 3);
    assert(cache.get(4, v) && v == 4);
}

static void testConcurrentAccess() {
    LruCache<int, int> cache(50);
    constexpr int kThreads = 4, kOps = 5000;
    std::thread threads[kThreads];
    for (int t = 0; t < kThreads; ++t) {
        threads[t] = std::thread([&cache, t] {
            int v = 0;
            for (int i = 0; i < kOps; ++i) {
                const int key = (t * kOps + i) % 200;
                switch (i % 3) {
                    case 0:  cache.put(key, key * 2);  break;
                    case 1:  cache.get(key, v);        break;
                    default: cache.erase(key);         break;
                }
            }
        });
    }
    for (auto& th : threads) th.join();
    assert(cache.size() <= cache.capacity());
    int v = 0;                          // cache still functional
    cache.put(999, 42);
    assert(cache.get(999, v) && v == 42);
    assert(cache.erase(999));
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrentAccess();
    return 0;
}
