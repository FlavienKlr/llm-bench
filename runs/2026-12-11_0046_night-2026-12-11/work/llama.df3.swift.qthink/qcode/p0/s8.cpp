// Thread-safe LRU cache (C++17) with get / put / erase and capacity eviction.
#include <cassert>
#include <cstdint>
#include <list>
#include <mutex>
#include <optional>
#include <random>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

template <typename Key, typename Value>
class LruCache {
  public:
    explicit LruCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<Value> get(const Key& key) {  // hit refreshes recency; miss does nothing
        std::lock_guard<std::mutex> lock(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second);
        return it->second->second;
    }

    void put(const Key& key, Value value) {  // insert or update, evicting the least recent
        std::lock_guard<std::mutex> lock(mu_);
        if (capacity_ == 0) return;
        auto it = index_.find(key);
        if (it != index_.end()) {
            it->second->second = std::move(value);
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (order_.size() >= capacity_) {  // room for exactly one new entry
            index_.erase(order_.back().first);
            order_.pop_back();
        }
        order_.emplace_front(key, std::move(value));
        index_.emplace(key, order_.begin());
    }

    bool erase(const Key& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        order_.erase(it->second);
        index_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mu_);
        return order_.size();
    }
    std::size_t capacity() const { return capacity_; }

    std::vector<Key> keysOldestFirst() const {  // test helper: LRU ... MRU
        std::lock_guard<std::mutex> lock(mu_);
        std::vector<Key> out;
        out.reserve(order_.size());
        for (auto it = order_.rbegin(); it != order_.rend(); ++it) out.push_back(it->first);
        return out;
    }

  private:
    using Entry = std::pair<Key, Value>;
    mutable std::mutex mu_;
    std::size_t capacity_;
    std::list<Entry> order_;  // front == most recently used
    std::unordered_map<Key, typename std::list<Entry>::iterator> index_;
};

static void testEvictionOrder() {
    LruCache<int, std::string> c(3);
    c.put(1, "one"); c.put(2, "two"); c.put(3, "three");
    assert(c.size() == 3);
    auto v1 = c.get(1);
    assert(v1 && *v1 == "one");
    std::vector<int> ord = c.keysOldestFirst();
    assert((ord == std::vector<int>{2, 3, 1}));
    c.put(4, "four");  // evicts 2
    auto v2 = c.get(2);
    assert(!v2.has_value());
    assert(c.size() == 3);
    c.put(5, "five");  // evicts 3
    auto v3 = c.get(3);
    assert(!v3.has_value());
    auto v4 = c.get(4);
    assert(v4 && *v4 == "four");
    auto v1b = c.get(1);
    assert(v1b && *v1b == "one");
    assert(c.size() == 3);
    ord = c.keysOldestFirst();
    assert((ord == std::vector<int>{5, 4, 1}));
}

static void testMissKeepsState() {
    LruCache<int, int> c(2);
    c.put(1, 10); c.put(2, 20);
    auto miss = c.get(99);
    assert(!miss.has_value());
    assert(c.size() == 2);
    c.put(3, 30);  // evicts 1, the least recent
    assert(!c.get(1).has_value());
    assert(c.get(2).value() == 20);
    assert(c.get(3).value() == 30);
}

static void testUpdateExistingKey() {
    LruCache<int, std::string> c(2);
    c.put(1, "a"); c.put(2, "b");
    c.put(1, "c");  // update: no eviction, key becomes most recent
    assert(c.size() == 2);
    auto v = c.get(1);
    assert(v && *v == "c");
    assert(c.get(2).value() == "b");
    c.put(3, "d");  // now 2 is least recent
    assert(!c.get(2).has_value());
    assert(c.get(1).value() == "c");
    assert(c.get(3).value() == "d");
}

static void testErase() {
    LruCache<int, int> c(3);
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    assert(c.erase(2));
    assert(!c.get(2).has_value());
    assert(!c.erase(2));   // repeated erase fails
    assert(!c.erase(42));  // missing key
    assert(c.size() == 2);
    assert(c.erase(1));
    assert(c.erase(3));
    assert(c.size() == 0);
    c.put(7, 7);
    assert(c.get(7).value() == 7);
}

static void testCapacityEdgeCases() {
    LruCache<int, int> one(1);
    one.put(1, 10); one.put(2, 20);
    assert(one.size() == 1);
    assert(!one.get(1).has_value());
    assert(one.get(2).value() == 20);

    LruCache<int, int> zero(0);
    zero.put(1, 10);
    assert(zero.size() == 0);
    assert(!zero.get(1).has_value());
    assert(!zero.erase(1));
}

static void testManyKeysInvariant() {
    LruCache<std::string, int> c(50);
    for (int i = 0; i < 5000; ++i) {
        c.put("k" + std::to_string(i % 300), i);
        if (i % 7 == 0) c.get("k0");
    }
    assert(c.size() == 50);
    std::vector<std::string> ord = c.keysOldestFirst();
    std::unordered_set<std::string> seen(ord.begin(), ord.end());
    assert(seen.size() == ord.size());
    c.put("fresh", 42);
    assert(c.size() == 50);
    assert(c.get("fresh").value() == 42);
}

static void testConcurrentMixed() {
    LruCache<int, int> cache(64);
    constexpr int kOps = 3000, kThreads = 4;
    std::vector<std::thread> pool;
    for (int t = 0; t < kThreads; ++t) {
        pool.emplace_back([&, t] {
            std::mt19937 rng(1000u + static_cast<std::uint32_t>(t));
            for (int i = 0; i < kOps; ++i) {
                const int key = static_cast<int>(rng() % 400);
                switch (rng() % 4) {
                    case 0: cache.erase(key); break;
                    case 1: (void)cache.get(key); break;
                    case 2: cache.put(key, key * 3); break;
                    default: assert(cache.size() <= cache.capacity()); break;
                }
            }
        });
    }
    for (std::thread& th : pool) th.join();
    assert(cache.size() <= cache.capacity());
    assert(cache.keysOldestFirst().size() == cache.size());
    for (int k = 0; k < 400; ++k) {
        auto v = cache.get(k);
        if (v) assert(*v == k * 3);
    }
}

static void testConcurrentDistinctKeys() {
    constexpr int kPer = 500, kThreads = 4;
    LruCache<int, int> cache(kPer * kThreads);  // no eviction expected
    std::vector<std::thread> pool;
    for (int t = 0; t < kThreads; ++t) {
        pool.emplace_back([&, t] {
            for (int i = 0; i < kPer; ++i) cache.put(t * kPer + i, t * 1000 + i);
        });
    }
    for (std::thread& th : pool) th.join();
    assert(cache.size() == kPer * kThreads);
    for (int t = 0; t < kThreads; ++t)
        for (int i = 0; i < kPer; ++i) assert(cache.get(t * kPer + i).value() == t * 1000 + i);
}

int main() {
    testEvictionOrder();
    testMissKeepsState();
    testUpdateExistingKey();
    testErase();
    testCapacityEdgeCases();
    testManyKeysInvariant();
    testConcurrentMixed();
    testConcurrentDistinctKeys();
    assert(LruCache<int, int>(4).capacity() == 4);
    return 0;
}
