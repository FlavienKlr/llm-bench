// Thread-safe LRU cache (C++17) with unit tests.
#include <algorithm>
#include <cassert>
#include <iostream>
#include <list>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {
        assert(capacity > 0 && "capacity must be positive");
    }
    LRUCache(const LRUCache&) = delete;
    LRUCache& operator=(const LRUCache&) = delete;

    // Returns true on hit; stores value in *out. Promotes key to most-recent.
    bool get(const K& key, V& out) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        lru_.splice(lru_.begin(), lru_, it->second);  // O(1) promote
        out = it->second->second;
        return true;
    }

    // Convenience overload; available only when V is default-constructible.
    template <typename U = V>
    std::enable_if_t<std::is_default_constructible<U>::value, std::optional<V>>
    get(const K& key) {
        V v{};
        if (get(key, v)) return v;
        return std::nullopt;
    }

    bool contains(const K& key) {
        std::lock_guard<std::mutex> lk(mu_);
        return index_.find(key) != index_.end();
    }

    // Inserts or updates; evicts least-recently-used when over capacity.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = index_.find(key);
        if (it != index_.end()) {
            it->second->second = value;
            lru_.splice(lru_.begin(), lru_, it->second);
            return;
        }
        if (lru_.size() >= capacity_) {
            auto last = std::prev(lru_.end());
            index_.erase(last->first);
            lru_.erase(last);
        }
        lru_.emplace_front(key, value);
        index_.emplace(key, lru_.begin());
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        lru_.erase(it->second);
        index_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lk(mu_);
        return lru_.size();
    }
    bool empty() const { return size() == 0; }

    // Keys ordered most-recent-first (diagnostic / test helper).
    std::vector<K> order() const {
        std::lock_guard<std::mutex> lk(mu_);
        std::vector<K> out;
        out.reserve(lru_.size());
        for (const auto& kv : lru_) out.push_back(kv.first);
        return out;
    }

private:
    using Node = std::pair<K, V>;
    std::size_t capacity_;
    mutable std::mutex mu_;
    std::list<Node> lru_;  // front = most recently used, back = eviction candidate
    std::unordered_map<K, typename std::list<Node>::iterator> index_;
};

static void test_eviction_order() {
    LRUCache<int, int> c(3);
    c.put(1, 10); c.put(2, 20); c.put(3, 30);
    assert(c.order() == std::vector<int>({3, 2, 1}));
    assert(c.get(3).value() == 30);              // promoting 3 keeps 1 as LRU
    c.put(4, 40);
    assert(c.size() == 3 && !c.contains(1));
    assert(c.order() == std::vector<int>({4, 3, 2}));
    LRUCache<int, int> one(1);
    one.put(1, 1); one.put(2, 2);
    assert(!one.contains(1) && one.get(2).value() == 2 && one.size() == 1);
}

static void test_update_existing_key() {
    LRUCache<std::string, int> c(2);
    c.put("a", 1); c.put("b", 2);
    c.put("a", 42);                              // update, no growth
    assert(c.size() == 2 && c.get("a").value() == 42);
    assert(c.order() == std::vector<std::string>({"a", "b"}));
    c.put("c", 3);                               // "b" is now LRU
    assert(!c.contains("b") && c.contains("a") && c.contains("c"));
    int v = 0;
    assert(c.get("a", v) && v == 42);
    assert(!c.get("zzz", v));
}

static void test_erase() {
    LRUCache<int, int> c(3);
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    assert(!c.erase(99));                        // missing key
    assert(c.erase(2) && !c.contains(2) && c.size() == 2);
    assert(c.order() == std::vector<int>({3, 1}));  // others untouched
    c.put(4, 4);
    assert(c.order() == std::vector<int>({4, 3, 1}));
    c.put(5, 5); c.put(6, 6);
    assert(c.order() == std::vector<int>({6, 5, 4}));  // 3,1 evicted in order
    assert(c.empty() == false && c.size() == 3);
}

static void test_concurrent() {
    constexpr int kThreads = 4, kIters = 5000, kCap = 32;
    LRUCache<int, int> cache(kCap);
    std::vector<std::thread> threads;
    std::atomic_long ops{0};
    for (int t = 0; t < kThreads; ++t) {
        threads.emplace_back([&cache, &ops, t] {
            unsigned long s = 12345u + 7919u * static_cast<unsigned>(t);
            auto rnd = [&s] { s = s * 1664525u + 1013904223u; return s; };
            for (int i = 0; i < kIters; ++i) {
                int key = static_cast<int>(rnd() % 96);
                switch (rnd() % 3) {
                    case 0: cache.put(key, i); break;
                    case 1: { int v = 0; if (cache.get(key, v)) assert(v <= i); } break;
                    default: cache.erase(key); break;
                }
                ops.fetch_add(1, std::memory_order_relaxed);
                assert(cache.size() <= static_cast<std::size_t>(kCap));
            }
        });
    }
    for (auto& th : threads) th.join();
    assert(ops.load() == static_cast<long>(kThreads) * kIters);
    auto ord = cache.order();
    std::set<int> uniq(ord.begin(), ord.end());
    assert(uniq.size() == ord.size() && cache.size() == ord.size());
    assert(!ord.empty() && cache.contains(ord.front()));
    assert(cache.get(ord.front()).has_value());
}

int main() {
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_concurrent();
    std::cout << "All LRU cache tests passed.\n";
}
