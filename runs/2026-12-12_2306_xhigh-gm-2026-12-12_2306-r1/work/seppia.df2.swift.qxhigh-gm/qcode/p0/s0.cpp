#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <thread>
#include <unordered_map>
#include <utility>

// Thread-safe LRU cache: most-recently-used key at front of list.
template <class K, class V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {
        assert(capacity > 0);
    }

    // Returns value if key present; promotes key to most-recently-used.
    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        items_.splice(items_.begin(), items_, it->second.second);
        return it->second.first;
    }

    // Inserts or updates a key; evicts least-recently-used if over capacity.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second.first = value;
            items_.splice(items_.begin(), items_, it->second.second);
            return;
        }
        items_.emplace_front(key, value);
        map_.emplace(key, std::pair<const V, decltype(items_)::iterator>(
            value, items_.begin()));
        if (map_.size() > capacity_) {
            map_.erase(items_.back().first);
            items_.pop_back();
        }
    }

    // Removes a key; returns true if it was present.
    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second.second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mu_);
        return map_.size();
    }

private:
    std::size_t capacity_;
    mutable std::mutex mu_;
    std::list<std::pair<K, V>> items_;
    std::unordered_map<K, std::pair<const V, decltype(items_)::iterator>> map_;
};

void test_eviction_order() {
    LRUCache<int, int> c(2);
    c.put(1, 10);
    c.put(2, 20);
    c.get(1);              // 1 becomes MRU; 2 is now LRU
    c.put(3, 30);          // evicts 2
    assert(c.get(1) == 10);
    assert(c.get(3) == 30);
    assert(!c.get(2));
    assert(c.size() == 2);
}

void test_update_existing_key() {
    LRUCache<int, int> c(2);
    c.put(1, 10);
    c.put(2, 20);
    c.put(1, 11);          // update, no size change
    assert(c.size() == 2);
    assert(c.get(1) == 11);
    c.put(3, 30);          // 2 is LRU and evicted; 1 was just read
    assert(!c.get(2));
    assert(c.get(1) == 11);
}

void test_erase() {
    LRUCache<int, int> c(3);
    c.put(1, 10);
    c.put(2, 20);
    assert(c.erase(2));
    assert(!c.erase(2));   // second erase misses
    assert(c.size() == 1);
    assert(c.get(2) == std::nullopt);
    assert(c.get(1) == 10);
}

void test_concurrent_access() {
    LRUCache<int, int> c(50);
    std::thread workers[4];
    for (int t = 0; t < 4; ++t) {
        workers[t] = std::thread([&c, t] {
            for (int i = 0; i < 1000; ++i) {
                int k = (t * 7 + i * 13) % 100;
                if (i % 3 == 0) c.get(k);
                else if (i % 5 == 0) c.erase(k);
                else c.put(k, k * 2);
            }
        });
    }
    for (auto& th : workers) th.join();
    assert(c.size() <= 50);
}

int main() {
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_concurrent_access();
    return 0;
}
