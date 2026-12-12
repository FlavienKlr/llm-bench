#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <optional>
#include <random>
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

    // Returns cached value; promotes key to most-recently-used.
    std::optional<V> get(const K& key) {
        std::unique_lock<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second); // MRU at front
        return it->second->second;
    }

    // Inserts or updates; evicts least-recently-used if over capacity.
    void put(const K& key, const V& value) {
        std::unique_lock<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        order_.emplace_front(key, value);
        map_[key] = order_.begin();
        if (order_.size() > capacity_) {
            auto last = std::prev(order_.end());
            map_.erase(last->first);
            order_.pop_back();
        }
    }

    // Removes a key; returns true if it was present.
    bool erase(const K& key) {
        std::unique_lock<std::mutex> lock(mutex_);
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

    // Snapshot of key order, oldest first (for tests).
    std::vector<K> order_oldest_first() const {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<K> out;
        out.reserve(order_.size());
        for (auto rit = order_.rbegin(); rit != order_.rend(); ++rit)
            out.push_back(rit->first);
        return out;
    }

private:
    mutable std::mutex mutex_;
    std::size_t capacity_;
    std::list<std::pair<K, V>> order_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

static void test_eviction_order() {
    LRUCache<int, std::string> c(2);
    c.put(1, "one");
    c.put(2, "two");
    assert(c.get(1).value() == "one");   // 1 becomes MRU
    c.put(3, "three");                   // evicts LRU key 2
    assert(!c.get(2).has_value());
    assert(c.get(1).value() == "one");
    assert(c.get(3).value() == "three");
    assert(c.size() == 2);
    const std::vector<int> want = {1, 3};
    assert(c.order_oldest_first() == want);
}

static void test_update_existing_key() {
    LRUCache<int, int> c(2);
    c.put(1, 10);
    c.put(2, 20);
    c.put(1, 11); // update, no eviction
    assert(c.size() == 2);
    assert(c.get(1).value() == 11);
    const std::vector<int> want = {2, 1};
    assert(c.order_oldest_first() == want); // 2 is now LRU
    c.put(3, 30);                            // evicts 2
    assert(!c.get(2).has_value());
    assert(c.get(1).value() == 11);
}

static void test_erase() {
    LRUCache<int, int> c(3);
    c.put(1, 1);
    c.put(2, 2);
    c.put(3, 3);
    assert(c.erase(2));
    assert(!c.erase(2));
    assert(!c.get(2).has_value());
    assert(c.size() == 2);
    const std::vector<int> want = {1, 3};
    assert(c.order_oldest_first() == want);
    assert(c.erase(1));
    c.put(4, 4);
    c.put(5, 5); // evicts 3
    assert(!c.get(3).has_value());
    assert(c.get(5).value() == 5);
}

static void test_concurrent_access() {
    LRUCache<int, int> c(50);
    auto worker = [&](std::uint32_t seed) {
        std::mt19937 rng(seed);
        for (int i = 0; i < 20000; ++i) {
            int key = static_cast<int>(rng() % 100);
            switch (rng() % 3) {
                case 0: c.put(key, key * 10); break;
                case 1: c.get(key); break;
                default: c.erase(key); break;
            }
        }
    };
    std::vector<std::thread> threads;
    threads.reserve(4);
    for (int t = 0; t < 4; ++t) threads.emplace_back(worker, 1234u + t);
    for (auto& th : threads) th.join();
    assert(c.size() <= 50);
    c.put(999, 42);
    assert(c.get(999).value() == 42);
}

int main() {
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_concurrent_access();
    return 0;
}
