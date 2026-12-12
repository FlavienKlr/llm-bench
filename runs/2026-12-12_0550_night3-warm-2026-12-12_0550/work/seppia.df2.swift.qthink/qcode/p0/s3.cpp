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

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    // Returns empty optional on miss; refreshes recency on hit.
    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        items_.splice(items_.begin(), items_, it->second);
        return it->second->second;
    }

    // Inserts or updates; evicts least-recently-used when over capacity.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        if (items_.size() >= capacity_) {
            if (items_.empty()) return;  // capacity 0 holds nothing
            map_.erase(std::prev(items_.end())->first);
            items_.pop_back();
        }
        items_.emplace_front(key, value);
        map_[key] = items_.begin();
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
    using List = std::list<std::pair<K, V>>;
    std::size_t capacity_;
    mutable std::mutex mutex_;
    List items_;                                        // front = most recent
    std::unordered_map<K, typename List::iterator> map_;
};

static void testEvictionOrder() {
    LRUCache<int, int> c(2);
    c.put(1, 100);
    c.put(2, 200);
    assert(c.get(1).value() == 100);   // 1 becomes most recent
    c.put(3, 300);                     // evicts 2
    assert(!c.get(2).has_value());
    assert(c.size() == 2);
    assert(c.get(1).value() == 100);
    assert(c.get(3).value() == 300);
    c.put(4, 400);                     // evicts 1
    assert(!c.get(1).has_value());
    assert(c.size() == 2);
}

static void testUpdateExistingKey() {
    LRUCache<int, int> c(3);
    c.put(1, 1);
    c.put(2, 2);
    c.put(1, 10);
    assert(c.size() == 2);
    assert(c.get(1).value() == 10);
    assert(c.get(2).value() == 2);
    c.put(1, 11);                      // update again, still one entry
    assert(c.size() == 2);
    assert(c.get(1).value() == 11);
    // Update must refresh recency: 2 is now the LRU victim.
    c.put(3, 3);
    c.put(4, 4);
    assert(c.size() == 3);
    assert(!c.get(2).has_value());
    assert(c.get(1).value() == 11);
}

static void testErase() {
    LRUCache<int, int> c(2);
    assert(!c.erase(42));
    c.put(1, 1);
    c.put(2, 2);
    assert(c.erase(1));
    assert(!c.get(1).has_value());
    assert(c.size() == 1);
    assert(!c.erase(1));
    c.put(3, 3);                       // list: [3, 2]
    assert(c.size() == 2);
    c.put(4, 4);                       // evicts 2
    assert(!c.get(2).has_value());
    assert(c.get(3).value() == 3);
    assert(c.get(4).value() == 4);
}

static void testConcurrentAccess() {
    constexpr std::size_t kCapacity = 100;
    LRUCache<int, int> cache(kCapacity);
    std::vector<std::thread> threads;
    threads.reserve(4);
    for (int t = 0; t < 4; ++t) {
        threads.emplace_back([&cache, t] {
            for (int i = 0; i < 500; ++i) {
                cache.put(t * 1000 + i, i);
                (void)cache.get(t * 1000 + i);
                if (i % 50 == 0) cache.erase(t * 1000 + i);
                assert(cache.size() <= kCapacity);
            }
        });
    }
    for (auto& th : threads) th.join();
    assert(cache.size() <= kCapacity);
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrentAccess();
    std::cout << "All tests passed\n";
    return 0;
}
