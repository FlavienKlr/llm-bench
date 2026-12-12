#include <cassert>
#include <cstddef>
#include <iostream>
#include <list>
#include <mutex>
#include <optional>
#include <random>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Thread-safe LRU cache: front of items_ is most recently used.
template <typename K, typename V>
class LruCache {
public:
    explicit LruCache(std::size_t capacity)
        : capacity_(capacity ? capacity : 1) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        items_.splice(items_.begin(), items_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lk(mu_);
        if (auto it = map_.find(key); it != map_.end()) {
            it->second->second = value;              // update in place
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        items_.emplace_front(key, value);
        map_[key] = items_.begin();
        if (items_.size() > capacity_) {             // evict least recently used
            map_.erase(items_.back().first);
            items_.pop_back();
        }
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lk(mu_);
        return map_.size();
    }
    std::size_t capacity() const { return capacity_; }

    std::vector<K> keysLeastToMostRecent() const {
        std::lock_guard<std::mutex> lk(mu_);
        return std::vector<K>(items_.rbegin(), items_.rend());
    }

private:
    mutable std::mutex mu_;
    std::size_t capacity_;
    std::list<std::pair<K, V>> items_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

static void testEvictionOrder() {
    LruCache<std::string, int> c(3);
    c.put("a", 1); c.put("b", 2); c.put("c", 3);
    assert(c.get("a") == 1);          // touch "a"
    c.put("d", 4);                    // evicts "b"
    assert(c.size() == 3);
    assert(!c.get("b"));
    assert(c.get("a") && c.get("c") && c.get("d"));
    const std::vector<std::string> expected{"c", "a", "d"};
    assert(c.keysLeastToMostRecent() == expected);
    c.get("c"); c.get("a");
    c.put("e", 5);                    // evicts "d"
    assert(!c.get("d") && c.get("e"));
    assert(c.size() == 3);
    std::cout << "eviction order ok\n";
}

static void testUpdateExistingKey() {
    LruCache<int, int> c(2);
    c.put(1, 100); c.put(2, 200);
    c.put(1, 111);                    // update: no eviction, refreshes recency
    assert(c.size() == 2);
    assert(c.get(2));                 // "2" is now the least recent
    c.put(3, 300);                    // evicts "2"
    assert(!c.get(2));
    assert(c.get(1).value() == 111);
    assert(c.get(3) == 300);
    c.put(1, 222);
    assert(c.get(1).value() == 222 && c.size() == 2);
    std::cout << "update ok\n";
}

static void testErase() {
    LruCache<int, int> c(4);
    for (int i = 1; i <= 4; ++i) c.put(i, i * i);
    assert(c.erase(3));
    assert(!c.erase(3));
    assert(c.size() == 3 && !c.get(3));
    c.put(3, 9);                      // size back to 4, nothing evicted
    assert(c.get(3).value() == 9 && c.get(4).value() == 16);
    LruCache<int, int> z(0);          // degenerate capacity is clamped to 1
    z.put(1, 1); z.put(2, 2);
    assert(z.size() == 1 && z.get(2) == 2 && !z.get(1));
    std::cout << "erase ok\n";
}

static void testConcurrent() {
    constexpr int kThreads = 4, kPerThread = 250;
    LruCache<int, int> big(static_cast<std::size_t>(kThreads * kPerThread));
    std::vector<std::thread> ts;
    for (int t = 0; t < kThreads; ++t) {
        ts.emplace_back([&big, t, kPerThread] {
            std::mt19937 rng(static_cast<unsigned>(t) + 1u);
            for (int i = 0; i < kPerThread; ++i) {
                const int key = t * kPerThread + i;
                big.put(key, key * 3);
                auto v = big.get(key);
                assert(v.has_value() && *v == key * 3);
                (void)rng;
            }
        });
    }
    for (auto& th : ts) th.join();
    assert(big.size() == static_cast<std::size_t>(kThreads * kPerThread));
    for (int k = 0; k < kThreads * kPerThread; ++k)
        assert(big.get(k).value_or(-1) == k * 3);

    LruCache<int, int> small(8);      // hammer eviction + erase paths
    std::vector<std::thread> hs;
    for (int t = 0; t < 4; ++t) {
        hs.emplace_back([&small] {
            std::mt19937 rng(0x5eedu + t);
            for (int i = 0; i < 5000; ++i) {
                const int key = static_cast<int>(rng() % 64);
                small.put(key, key);
                (void)small.get(key);
                (void)small.erase(key);
                assert(small.size() <= small.capacity());
            }
        });
    }
    for (auto& th : hs) th.join();
    assert(small.size() <= small.capacity());
    std::cout << "concurrency ok\n";
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrent();
    std::cout << "all tests passed\n";
    return 0;
}
