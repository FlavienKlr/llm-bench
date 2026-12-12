#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t cap) : capacity_(cap) { assert(cap > 0); }

    // Returns cached value or nullopt. Promotes on hit.
    std::optional<V> get(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        list_.splice(list_.begin(), list_, it->second.listIt);
        return it->second.value;
    }

    // Inserts or updates. Evicts LRU when over capacity.
    void put(const K& key, const V& value) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second.value = value;
            list_.splice(list_.begin(), list_, it->second.listIt);
            return;
        }
        if (list_.size() == capacity_) {
            map_.erase(list_.back().first);
            list_.pop_back();
        }
        list_.emplace_front(key, value);
        map_[key] {value, list_.begin()};
    }

    bool erase(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second.listIt);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock lock(mu_);
        return map_.size();
    }

private:
    struct Entry { V value; typename std::list<K>::iterator listIt; };
    std::size_t capacity_;
    mutable std::shared_mutex mu_;
    std::list<K> list_;  // front = MRU, back = LRU
    std::unordered_map<K, Entry> map_;
};

static void test_eviction() {
    LRUCache<int, int> c(2);
    c.put(1, 10); c.put(2, 20);
    c.put(3, 30);  // evicts 1 (LRU)
    assert(c.get(1) == std::nullopt);
    assert(c.get(2) == 20);
    assert(c.get(3) == 30);
    assert(c.size() == 2);
}

static void test_update_existing() {
    LRUCache<int, std::string> c(3);
    c.put(1, "a"); c.put(2, "b");
    c.put(1, "z");  // update 1, promotes to MRU
    assert(c.get(1) == "z");
    c.put(3, "c"); c.put(4, "d");  // evicts 2 (LRU)
    assert(c.get(2) == std::nullopt);
    assert(c.get(1) == "z");
    assert(c.size() == 2);
}

static void test_erase() {
    LRUCache<int, int> c(3);
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    assert(c.erase(2));
    assert(!c.erase(2));
    assert(c.get(2) == std::nullopt);
    assert(c.size() == 2);
    assert(c.get(1) == 1 && c.get(3) == 3);
}

static void test_eviction_order_promotion() {
    LRUCache<int, int> c(3);
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    c.get(1);            // promote 1 -> order: 1,3,2
    c.put(4, 4);         // evict 2
    assert(c.get(2) == std::nullopt);
    assert(c.get(1) == 1);
    assert(c.get(3) == 3);
    assert(c.get(4) == 4);
}

static void test_concurrent() {
    LRUCache<int, int> cache(50);
    constexpr int kIters = 2000;
    std::thread workers[4];
    for (int t = 0; t < 4; ++t) {
        workers[t] = std::thread([&cache, t]() {
            for (int i = 0; i < kIters; ++i) {
                int key = (t * kIters + i) % 100;
                cache.put(key, key * 10);
                cache.get(key);
                if (i % 5 == 0) cache.erase(key + 1);
            }
        });
    }
    for (auto& th : workers) th.join();
    // Cache must still be in a consistent state.
    assert(cache.size() <= 50);
}

int main() {
    test_eviction();
    test_update_existing();
    test_erase();
    test_eviction_order_promotion();
    test_concurrent();
    std::ostringstream msg; msg << "All tests passed.";
    std::cout << msg.str() << "\n";
}
