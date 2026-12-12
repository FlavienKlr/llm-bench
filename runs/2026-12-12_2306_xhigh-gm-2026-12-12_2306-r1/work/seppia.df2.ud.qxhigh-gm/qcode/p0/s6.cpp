#include <cassert>
#include <cstddef>
#include <cstdio>
#include <list>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Thread-safe LRU cache template. Front of order_ is the most-recently-used
// entry; the back is least-recently-used and evicted when capacity is hit.
template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {
        assert(capacity_ > 0);
    }
    LRUCache(const LRUCache&) = delete;
    LRUCache& operator=(const LRUCache&) = delete;

    // Returns a copy of the value if the key exists, marking it MRU.
    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second);
        return it->second->second;
    }

    bool contains(const K& key) {
        std::lock_guard<std::mutex> lk(mu_);
        return map_.find(key) != map_.end();
    }

    // Inserts or updates a key, evicting the LRU entry if at capacity.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lk(mu_);
        if (auto it = map_.find(key); it != map_.end()) {
            it->second->second = value;            // update existing key
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (map_.size() >= capacity_) {            // evict least-recently-used
            map_.erase(order_.back().first);
            order_.pop_back();
        }
        order_.emplace_front(key, value);
        map_[key] = order_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lk(mu_);
        return map_.size();
    }

    // Test helper: keys ordered from most- to least-recently-used.
    std::vector<K> keysMRUtoLRU() const {
        std::lock_guard<std::mutex> lk(mu_);
        std::vector<K> out;
        out.reserve(order_.size());
        for (const auto& kv : order_) out.push_back(kv.first);
        return out;
    }

private:
    using List = std::list<std::pair<K, V>>;
    std::size_t capacity_;
    mutable std::mutex mu_;
    List order_;                                    // front = MRU, back = LRU
    std::unordered_map<K, typename List::iterator> map_;
};

static void testEvictionOrder() {
    LRUCache<int, int> c(3);
    c.put(1, 10);
    c.put(2, 20);
    c.put(3, 30);                    // order MRU..LRU: 3, 2, 1
    assert(c.get(1).value() == 10);  // touch 1 -> 1, 3, 2
    c.put(4, 40);                    // evicts LRU key 2 -> 4, 1, 3
    const std::vector<int> expected{4, 1, 3};
    assert(c.keysMRUtoLRU() == expected);
    assert(!c.get(2).has_value());
    assert(c.get(1).has_value() && c.get(3).has_value() && c.get(4).has_value());
    assert(c.size() == 3);
}

static void testUpdateExistingKey() {
    LRUCache<std::string, int> c(2);
    c.put("a", 1);
    c.put("b", 2);
    c.put("a", 100);                 // update in place, no eviction
    assert(c.size() == 2);
    assert(c.get("a").value() == 100);
    const std::vector<std::string> expected{"a", "b"};  // "a" is now MRU
    assert(c.keysMRUtoLRU() == expected);
    c.put("c", 3);                   // evicts LRU "b"
    assert(!c.contains("b") && c.get("c").has_value());
    assert(c.size() == 2);
}

static void testErase() {
    LRUCache<int, int> c(3);
    c.put(1, 1);
    c.put(2, 2);
    c.put(3, 3);
    assert(c.erase(2));
    assert(!c.erase(2));             // already gone
    assert(!c.contains(2));
    assert(c.size() == 2);
    c.put(4, 4);                     // evicts LRU key 1 -> 4, 3
    assert(!c.contains(1));
    const std::vector<int> expected{4, 3};
    assert(c.keysMRUtoLRU() == expected);
}

static void testConcurrentAccess() {
    constexpr std::size_t kCapacity = 50;
    constexpr int kThreads = 4;
    constexpr int kOps = 5000;
    LRUCache<int, int> c(kCapacity);
    std::vector<std::thread> pool;
    pool.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t) {
        pool.emplace_back([&c, t] {
            for (int i = 0; i < kOps; ++i) {
                const int key = (t * kOps + i) % 200;  // overlap across threads
                switch (i % 4) {
                    case 0: c.erase(key); break;
                    case 1: (void)c.get(key); break;
                    case 2: c.put(key, key * 10); break;
                    default: (void)c.contains(key); break;
                }
                assert(c.size() <= kCapacity);  // invariant under contention
            }
        });
    }
    for (auto& th : pool) th.join();
    assert(c.size() <= kCapacity);
    assert(c.size() > 0);            // cache survived the churn
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrentAccess();
    std::puts("All LRU cache tests passed.");
    return 0;
}
