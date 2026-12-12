#include <cassert>
#include <cstddef>
#include <iostream>
#include <list>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Thread-safe LRU cache. list_ stores {key, value}; front = most recently used.
template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    // Returns the cached value, or nullopt; promotes the key to MRU.
    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        list_.splice(list_.begin(), list_, it->second);
        return it->second->second;
    }

    // Inserts or updates a key; evicts the LRU entry when over capacity.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (capacity_ == 0) return;
        auto it = map_.find(key);
        if (it != map_.end()) {                 // update existing key
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        if (map_.size() >= capacity_) {         // evict least recently used
            map_.erase(list_.back().first);
            list_.pop_back();
        }
        list_.emplace_front(key, value);
        map_[key] = list_.begin();
    }

    // Removes a key; returns true iff it was present.
    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.size();
    }

    // Keys ordered most- to least-recently-used (exposed for tests).
    std::vector<K> mruOrder() const {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<K> out;
        out.reserve(list_.size());
        for (const auto& kv : list_) out.push_back(kv.first);
        return out;
    }

private:
    using ListIt = typename std::list<std::pair<K, V>>::iterator;
    std::size_t capacity_;
    mutable std::mutex mutex_;
    std::list<std::pair<K, V>> list_;  // front = MRU, back = LRU
    std::unordered_map<K, ListIt> map_;
};

static void testGetPutAndEvictionOrder() {
    LRUCache<int, int> c(3);
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    assert(c.size() == 3);
    assert(c.get(1).value_or(0) == 1);       // touch key 1 -> MRU
    c.put(4, 4);                             // cache full: evict LRU key 2
    auto ord = c.mruOrder();
    assert(ord.size() == 3 && ord[0] == 4 && ord[1] == 1 && ord[2] == 3);
    assert(!c.get(2).has_value());
    assert(c.get(1).value_or(0) == 1 && c.get(3).value_or(0) == 3);
    assert(c.get(4).value_or(0) == 4);       // order is now [4, 3, 1]
    c.put(5, 5);                             // evicts LRU key 1
    assert(!c.get(1).has_value());
    assert(c.get(3).has_value() && c.size() == 3);
}

static void testUpdateExistingKey() {
    LRUCache<std::string, int> c(2);
    c.put("x", 1);
    c.put("y", 2);
    c.put("x", 10);                          // update; x becomes MRU
    assert(c.get("x").value_or(0) == 10);
    assert(c.size() == 2);
    c.put("z", 3);                           // evicts LRU key "y"
    assert(!c.get("y").has_value());
    assert(c.get("x").has_value() && c.get("z").has_value());
}

static void testErase() {
    LRUCache<int, int> c(2);
    c.put(1, 1);
    c.put(2, 2);
    assert(c.erase(1));
    assert(!c.erase(1));                     // second erase misses
    assert(c.size() == 1);
    assert(!c.get(1).has_value());
    assert(c.get(2).value_or(0) == 2);
    c.put(1, 10);                            // order [1, 2]
    c.put(3, 30);                            // evicts LRU key 2
    assert(!c.get(2).has_value());
    assert(c.get(1).value_or(0) == 10 && c.get(3).value_or(0) == 30);
    assert(c.size() == 2);
}

static void testConcurrentAccess() {
    LRUCache<int, int> c(50);
    for (int i = 0; i < 50; ++i) c.put(i, i * 2);

    auto worker = [&c](int id) {
        for (int i = 0; i < 2000; ++i) {
            int key = (i * 4 + id) % 120;
            switch (i % 4) {
                case 0:  c.put(key, key * 2); break;
                case 1:  (void)c.get(key);    break;
                case 2:  (void)c.erase(key);  break;
                default: c.put(key, key * 2); (void)c.get(key); break;
            }
        }
    };

    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t) threads.emplace_back(worker, t);
    for (auto& th : threads) th.join();

    assert(c.size() <= 50);
    // Every writer stores key*2 for each key, so cached values must match.
    for (int key = 0; key < 120; ++key) {
        auto v = c.get(key);
        if (v) assert(v.value() == key * 2);
    }
}

int main() {
    testGetPutAndEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrentAccess();
    std::cout << "All tests passed.\n";
    return 0;
}
