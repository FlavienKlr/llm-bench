#include <cassert>
#include <cstddef>
#include <iterator>
#include <list>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>

// Thread-safe Least-Recently-Used cache. Front of the list is the most
// recently used entry; the back is the eviction candidate (LRU).
template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    LRUCache(const LRUCache&) = delete;
    LRUCache& operator=(const LRUCache&) = delete;

    // Returns the value if the key is present; refreshes its recency.
    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = index_.find(key);
        if (it == index_.end()) return std::nullopt;
        items_.splice(items_.begin(), items_, it->second); // mark MRU
        return it->second->second;
    }

    // Inserts or updates a key, evicting the LRU entry if over capacity.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mtx_);
        if (auto it = index_.find(key); it != index_.end()) {
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second); // mark MRU
            return;
        }
        items_.emplace_front(key, value);
        index_.emplace(key, items_.begin());
        if (index_.size() > capacity_) {
            auto lru = std::prev(items_.end());
            index_.erase(lru->first);
            items_.pop_back();
        }
    }

    // Removes a key; returns true only if it was present.
    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        items_.erase(it->second);
        index_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mtx_);
        return index_.size();
    }

private:
    using Node = std::pair<K, V>;
    using ListIt = typename std::list<Node>::iterator;

    std::size_t capacity_;              // fixed after construction
    mutable std::mutex mtx_;
    std::list<Node> items_;             // front = MRU, back = LRU
    std::unordered_map<K, ListIt> index_;
};

static void test_basic_put_get() {
    LRUCache<int, std::string> c(2);
    assert(!c.get(1).has_value());
    c.put(1, "one");
    assert(c.get(1).value() == "one");
    assert(c.size() == 1);
}

static void test_eviction_order() {
    LRUCache<int, int> c(2);
    c.put(1, 10);
    c.put(2, 20);
    assert(c.get(1).value() == 10);  // 1 becomes MRU, so 2 is now LRU
    c.put(3, 30);                    // must evict 2, not 1
    assert(!c.get(2).has_value());
    assert(c.get(1).value() == 10);
    assert(c.get(3).value() == 30);
    assert(c.size() == 2);

    LRUCache<int, int> one(1);       // capacity-1 cache
    one.put(1, 100);
    one.put(2, 200);
    assert(!one.get(1).has_value());
    assert(one.get(2).value() == 200);
}

static void test_update_existing_key() {
    LRUCache<int, int> c(3);
    c.put(7, 1);
    c.put(7, 42);                    // overwrite, no new entry
    assert(c.size() == 1);
    assert(c.get(7).value() == 42);

    c.put(1, 10);
    c.put(2, 20);                    // MRU->LRU: 2, 1, 7
    c.put(7, 7);                     // update refreshes 7: 7, 2, 1
    c.put(3, 30);                    // full; evicts LRU key 1
    assert(!c.get(1).has_value());
    assert(c.get(7).value() == 7);
    assert(c.get(2).value() == 20);
    assert(c.get(3).value() == 30);
}

static void test_erase() {
    LRUCache<int, int> c(2);
    c.put(1, 10);
    c.put(2, 20);
    assert(c.erase(1));
    assert(!c.erase(1));             // second erase reports absent
    assert(!c.get(1).has_value());
    assert(c.size() == 1);

    c.put(3, 30);                    // fills cache
    c.put(4, 40);                    // evicts LRU key 2
    assert(!c.get(2).has_value());
    assert(c.get(3).value() == 30);
    assert(c.get(4).value() == 40);
}

static void test_concurrent_access() {
    constexpr std::size_t kCapacity = 50;
    LRUCache<int, int> cache(kCapacity);
    for (int i = 0; i < 200; ++i) cache.put(i, i * 2);

    auto worker = [&cache](int id) {
        for (int i = 0; i < 20000; ++i) {
            int key = (id * 7919 + i * 31) % 300;  // overlapping keys
            if (i % 4 == 0) cache.get(key);
            else if (i % 4 == 1) cache.put(key, key + id);
            else cache.erase(key);
        }
    };

    std::thread threads[4];
    for (int id = 1; id <= 4; ++id) threads[id - 1] = std::thread(worker, id);
    for (auto& t : threads) t.join();

    assert(cache.size() <= kCapacity);
    cache.put(123456, 654321);       // cache still fully functional
    assert(cache.get(123456).value() == 654321);
}

int main() {
    test_basic_put_get();
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_concurrent_access();
    return 0;
}
