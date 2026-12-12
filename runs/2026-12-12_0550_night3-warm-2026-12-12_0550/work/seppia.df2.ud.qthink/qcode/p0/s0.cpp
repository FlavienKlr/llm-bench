#include <cassert>
#include <iostream>
#include <list>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename K, typename V>
class LruCache {
public:
    explicit LruCache(std::size_t capacity) : capacity_(capacity) {}

    // Returns the value if present (and marks it most-recently-used), else nullopt.
    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second); // move to front (MRU)
        return it->second->second;
    }

    // Inserts or updates a key; evicts the least-recently-used entry if full.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mu_);
        if (capacity_ == 0) return;
        auto it = index_.find(key);
        if (it != index_.end()) {               // update existing key, refresh MRU
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (index_.size() >= capacity_) {       // evict LRU (back of list)
            auto lru = std::prev(order_.end());
            index_.erase(lru->first);
            order_.pop_back();
        }
        order_.emplace_front(key, value);
        index_[key] = order_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        order_.erase(it->second);
        index_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mu_);
        return index_.size();
    }

    std::size_t capacity() const { return capacity_; }

private:
    mutable std::mutex mu_;
    std::size_t capacity_;
    std::list<std::pair<K, V>> order_; // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> index_;
};

static void testEvictionOrder() {
    LruCache<int, int> c(2);
    c.put(1, 10);
    c.put(2, 20);
    assert(*c.get(1) == 10);   // 2 becomes least-recently-used
    c.put(3, 30);              // evicts 2
    assert(!c.get(2).has_value());
    assert(*c.get(1) == 10);
    assert(*c.get(3) == 30);   // 1 becomes least-recently-used
    c.put(4, 40);              // evicts 1
    assert(!c.get(1).has_value());
    assert(*c.get(3) == 30);
    assert(*c.get(4) == 40);
    assert(c.size() == 2);
}

static void testUpdateExisting() {
    LruCache<std::string, int> c(2);
    c.put("a", 1);
    c.put("b", 2);
    c.put("a", 100);           // update in place, no eviction
    assert(c.size() == 2);
    assert(*c.get("a") == 100);
    assert(*c.get("b") == 2);
}

static void testErase() {
    LruCache<int, int> c(3);
    c.put(1, 1);
    c.put(2, 2);
    assert(c.erase(1) == true);
    assert(c.erase(1) == false);
    assert(!c.get(1).has_value());
    assert(c.size() == 1);
    c.put(3, 3);
    c.put(4, 4);
    c.put(5, 5);               // cache fills up, key 2 is evicted
    assert(c.size() == 3);
    assert(!c.get(2).has_value());
    assert(*c.get(5) == 5);
}

static void testConcurrent() {
    LruCache<int, int> cache(25);
    auto worker = [&cache](int id) {
        for (int i = 0; i < 10000; ++i) {
            int key = id * 1000 + (i % 50); // disjoint key range per thread
            cache.put(key, key * 2);
            auto v = cache.get(key);
            if (v) assert(*v == key * 2);   // value must never be corrupted
            cache.erase(key + 100000);      // concurrent erase traffic (no-ops)
        }
    };
    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t) threads.emplace_back(worker, t);
    for (auto& th : threads) th.join();
    assert(cache.size() == cache.capacity()); // 200 distinct keys pushed through
    assert(cache.size() <= 25);
}

int main() {
    testEvictionOrder();
    testUpdateExisting();
    testErase();
    testConcurrent();
    std::cout << "All tests passed." << std::endl;
    return 0;
}
