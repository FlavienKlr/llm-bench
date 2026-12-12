#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {
        assert(capacity > 0);
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {                 // update existing key
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        items_.emplace_front(key, value);       // insert as most-recently-used
        map_.emplace(key, items_.begin());
        if (items_.size() > capacity_) {        // evict least-recently-used
            map_.erase(items_.back().first);
            items_.pop_back();
        }
    }

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        items_.splice(items_.begin(), items_, it->second);
        return it->second->second;
    }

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
        return map_.size();
    }

private:
    using Entry  = std::pair<K, V>;
    using ListIt = typename std::list<Entry>::iterator;

    std::size_t capacity_;
    mutable std::mutex mutex_;
    std::list<Entry> items_;   // front = most recently used
    std::unordered_map<K, ListIt> map_;
};

// ----------------------------- unit tests -----------------------------

static void test_basic_get_put() {
    LRUCache<int, std::string> c(2);
    assert(!c.get(1).has_value());
    c.put(1, "one");
    assert(c.get(1).value() == "one");
    assert(c.size() == 1);
}

static void test_eviction_order() {
    LRUCache<int, int> c(3);
    c.put(1, 10);
    c.put(2, 20);
    c.put(3, 30);
    assert(c.get(1).value() == 10);  // 1 becomes MRU, 2 becomes LRU
    c.put(4, 40);                    // must evict key 2
    assert(!c.get(2).has_value());
    assert(c.get(1).value() == 10);
    assert(c.get(3).value() == 30);
    assert(c.get(4).value() == 40);
    assert(c.size() == 3);
}

static void test_update_existing_key() {
    LRUCache<int, int> c(2);
    c.put(1, 10);
    c.put(2, 20);
    c.put(1, 11);                     // update: size unchanged, 1 is MRU
    assert(c.size() == 2);
    assert(c.get(1).value() == 11);
    c.put(3, 30);                     // evicts 2, not 1
    assert(!c.get(2).has_value());
    assert(c.get(1).value() == 11);
    assert(c.get(3).value() == 30);
}

static void test_erase() {
    LRUCache<int, int> c(3);
    c.put(1, 10);
    c.put(2, 20);
    c.put(3, 30);
    assert(c.erase(2));
    assert(!c.erase(2));              // second erase fails
    assert(!c.get(2).has_value());
    assert(c.size() == 2);
    c.put(4, 40);                     // 1 is now LRU and must be evicted
    assert(!c.get(1).has_value());
    assert(c.get(3).value() == 30);
    assert(c.get(4).value() == 40);
}

static void test_concurrent_access() {
    constexpr int kThreads = 4;
    constexpr int kKeys = 1000;
    LRUCache<int, int> c(500);        // overlapping key ranges force contention
    std::vector<std::thread> threads;
    threads.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t) {
        threads.emplace_back([&c, t]() {
            for (int i = 0; i < kKeys; ++i) {
                c.put(i, i * t);
                (void)c.get(i);
            }
        });
    }
    for (auto& th : threads) th.join();
    assert(c.size() == 500);          // 1000 distinct keys inserted, capped
    for (int i = 0; i < kKeys; ++i) (void)c.get(i);  // post-join sanity scan
}

int main() {
    test_basic_get_put();
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_concurrent_access();
    return 0;
}
