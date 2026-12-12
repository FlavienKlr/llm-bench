// Thread-safe LRU cache (C++17) with unit tests.
#include <atomic>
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

template <typename Key, typename Value>
class LruCache {
public:
    explicit LruCache(std::size_t capacity) : capacity_(capacity) {}

    // Hit: returns value and marks |key| most-recently-used. Miss: nullopt.
    std::optional<Value> get(const Key& key) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return std::nullopt;
        items_.splice(items_.end(), items_, it->second);  // move to MRU end
        return it->second->second;
    }

    // Inserts or updates |key|, evicting least-recently-used entries if needed.
    void put(const Key& key, const Value& value) {
        if (capacity_ == 0) return;
        std::lock_guard<std::mutex> lk(mu_);
        if (auto it = index_.find(key); it != index_.end()) {
            it->second->second = value;                  // update in place
            items_.splice(items_.end(), items_, it->second);
            return;
        }
        while (items_.size() == capacity_) {              // capacity eviction
            index_.erase(items_.front().first);
            items_.pop_front();
        }
        items_.emplace_back(key, value);
        index_.emplace(key, std::prev(items_.end()));
    }

    bool erase(const Key& key) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        items_.erase(it->second);
        index_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lk(mu_);
        return items_.size();
    }

    // Test helper: keys ordered least-recently-used first.
    std::vector<Key> lruToMru() const {
        std::lock_guard<std::mutex> lk(mu_);
        std::vector<Key> out;
        out.reserve(items_.size());
        for (const auto& kv : items_) out.push_back(kv.first);
        return out;
    }

private:
    std::size_t capacity_;
    mutable std::mutex mu_;
    std::list<std::pair<Key, Value>> items_;  // front = LRU, back = MRU
    using It = typename std::list<std::pair<Key, Value>>::iterator;
    std::unordered_map<Key, It> index_;
};

static void testEvictionOrder() {
    LruCache<int, int> c(3);
    c.put(1, 100); c.put(2, 200); c.put(3, 300);
    assert(c.get(1) == 100);                          // touch 1 -> order 2,3,1
    assert(c.lruToMru() == std::vector<int>({2, 3, 1}));
    c.put(4, 400);                                    // evicts 2 (LRU)
    assert(!c.get(2) && c.size() == 3);
    assert(c.lruToMru() == std::vector<int>({3, 1, 4}));
}

static void testUpdateExistingKey() {
    LruCache<int, int> c(2);
    c.put(1, 1); c.put(2, 2);
    c.put(1, 11);                                     // update, not insert
    assert(c.size() == 2 && c.get(1) == 11);
    assert(c.lruToMru() == std::vector<int>({2, 1}));
    c.put(3, 3);                                      // evicts 2, keeps 1
    assert(!c.get(2) && c.get(1) == 11 && c.get(3) == 3);
}

static void testErase() {
    LruCache<std::string, int> c(3);
    c.put("a", 1); c.put("b", 2); c.put("c", 3);
    assert(c.erase("b") && !c.erase("b"));
    assert(c.size() == 2 && !c.get("b"));
    c.put("d", 4);                                    // a,c,d (full)
    c.put("e", 5);                                    // evicts a -> c,d,e
    assert(!c.get("a") && c.get("c") == 3);
    assert(c.lruToMru() == std::vector<std::string>({"c", "d", "e"}));
    assert(c.erase("d") && c.lruToMru() == std::vector<std::string>({"c", "e"}));
}

static void testCapacityEdges() {
    LruCache<int, int> zero(0);
    zero.put(1, 1);
    assert(zero.size() == 0 && !zero.get(1));
    LruCache<int, int> one(1);
    one.put(1, 1); one.put(2, 2);
    assert(one.size() == 1 && !one.get(1) && one.get(2) == 2);
}

static void testConcurrent() {
    LruCache<int, int> cache(64);
    constexpr int kKeys = 200, kIters = 5000, kThreads = 4;
    std::atomic<int> ops{0};
    std::vector<std::thread> ts;
    for (int t = 0; t < kThreads; ++t)
        ts.emplace_back([&cache, &ops, t] {
            for (int i = 0; i < kIters; ++i) {
                const int key = (t * 31 + i * 7) % kKeys;
                cache.put(key, key * 10);              // same value for same key
                auto v = cache.get(key);
                assert(!v || *v == key * 10);          // no torn/lost writes
                if (i % 5 == 0) cache.erase((key + 1) % kKeys);
                assert(cache.size() <= 64);            // capacity respected
                ops.fetch_add(1);
            }
        });
    for (auto& th : ts) th.join();
    assert(ops.load() == kThreads * kIters && cache.size() <= 64);
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testCapacityEdges();
    testConcurrent();
    std::cout << "all tests passed\n";
    return 0;
}
