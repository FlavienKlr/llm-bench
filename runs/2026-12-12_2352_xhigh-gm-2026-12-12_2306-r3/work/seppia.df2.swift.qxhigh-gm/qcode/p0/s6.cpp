// Thread-safe LRU cache template + unit tests (C++17).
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

template <typename Key, typename Value>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    LRUCache(const LRUCache&) = delete;
    LRUCache& operator=(const LRUCache&) = delete;

    // Returns the value and marks the key most-recently-used, or nullopt.
    std::optional<Value> get(const Key& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second);  // refresh recency
        return it->second->second;
    }

    // Inserts or updates; evicts least-recently-used entries to fit capacity.
    void put(const Key& key, const Value& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (capacity_ == 0) return;
        auto it = index_.find(key);
        if (it != index_.end()) {  // update in place, no eviction
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        while (index_.size() >= capacity_) {  // drop LRU (list back)
            index_.erase(std::prev(order_.end())->first);
            order_.pop_back();
        }
        order_.push_front(Ordered{key, value});
        index_.emplace(key, order_.begin());
    }

    bool erase(const Key& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        order_.erase(it->second);
        index_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return index_.size();
    }

    std::vector<Key> snapshot() const {  // MRU first, LRU last
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<Key> keys;
        keys.reserve(order_.size());
        for (const auto& entry : order_) keys.push_back(entry.first);
        return keys;
    }

private:
    using Ordered = std::pair<Key, Value>;
    using List = std::list<Ordered>;

    std::size_t capacity_;
    mutable std::mutex mutex_;
    List order_;  // front = most recently used
    std::unordered_map<Key, typename List::iterator> index_;
};

static void test_eviction_order() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.size() == 3);
    assert(cache.get(1).value() == 10);
    assert((cache.snapshot() == std::vector<int>{1, 3, 2}));
    cache.put(4, 40);  // evicts LRU key 2
    assert(cache.size() == 3);
    assert((cache.snapshot() == std::vector<int>{4, 1, 3}));
    assert(!cache.get(2).has_value());
    assert(cache.get(3).value() == 30);
    cache.put(5, 50);  // evicts LRU key 1
    assert((cache.snapshot() == std::vector<int>{5, 3, 4}));
    assert(!cache.get(99).has_value());
}

static void test_update_existing_key() {
    LRUCache<std::string, int> cache(2);
    cache.put("a", 1);
    cache.put("b", 2);
    cache.put("a", 100);  // update: no growth, becomes MRU
    assert(cache.size() == 2);
    assert((cache.snapshot() == std::vector<std::string>{"a", "b"}));
    assert(cache.get("a").value() == 100);
    cache.put("c", 3);  // evicts LRU "b"
    assert(cache.size() == 2);
    assert(!cache.get("b").has_value());
    assert(cache.get("a").value() == 100);
    assert(cache.get("c").value() == 3);
    cache.put("c", 7);  // capacity-1 behaviour sanity check elsewhere
    assert(cache.size() == 2);
}

static void test_erase_and_small_capacities() {
    LRUCache<int, int> cache(3);
    for (int i = 1; i <= 3; ++i) cache.put(i, i * 10);
    assert(cache.erase(2));
    assert(!cache.erase(2));
    assert(!cache.erase(99));
    assert(cache.size() == 2);
    assert((cache.snapshot() == std::vector<int>{3, 1}));
    cache.put(4, 40);  // must evict 1, since 2 is gone
    assert((cache.snapshot() == std::vector<int>{4, 3}));
    assert(!cache.erase(1));
    assert(cache.erase(4) && cache.erase(3));
    assert(cache.size() == 0);
    cache.put(7, 70);
    assert(cache.get(7).value() == 70);

    LRUCache<int, int> one(1);
    one.put(1, 1);
    one.put(2, 2);
    assert(one.size() == 1);
    assert((one.snapshot() == std::vector<int>{2}));
    assert(!one.get(1).has_value());

    LRUCache<int, int> zero(0);
    zero.put(1, 1);
    assert(zero.size() == 0);
    assert(!zero.get(1).has_value());
}

static void test_concurrent_access() {
    constexpr std::size_t kCapacity = 500;
    constexpr int kThreads = 4, kIters = 2000, kStride = 100000;
    LRUCache<int, int> cache(kCapacity);
    std::vector<std::thread> pool;
    pool.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t) {
        pool.emplace_back([&cache, t] {
            const int base = t * kStride;  // disjoint key space per thread
            for (int j = 0; j < kIters; ++j) {
                cache.put(base + j, j);
                if (j % 4 == 0) (void)cache.get(base + j);
                if (j > 7) (void)cache.erase(base + j - 8);
            }
        });
    }
    for (auto& worker : pool) worker.join();

    assert(cache.size() <= kCapacity);
    assert(cache.size() >= 1);
    for (int key : cache.snapshot()) {  // each key written once, value == j
        auto value = cache.get(key);
        assert(value.has_value());
        assert(value.value() == key % kStride);
    }
}

int main() {
    test_eviction_order();
    test_update_existing_key();
    test_erase_and_small_capacities();
    test_concurrent_access();
    std::puts("all tests passed");
    return 0;
}
