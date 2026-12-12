// Thread-safe LRU cache in C++17, plus self-contained unit tests.
#include <array>
#include <atomic>
#include <cassert>
#include <cstddef>
#include <cstdio>
#include <initializer_list>
#include <list>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename Key, typename Value>
class LruCache {
public:
    explicit LruCache(std::size_t capacity) : capacity_(capacity) {
        if (capacity == 0) throw std::invalid_argument("LruCache: capacity must be > 0");
    }
    LruCache(const LruCache&) = delete;
    LruCache& operator=(const LruCache&) = delete;

    // On a hit, fills `out` and returns true; the key becomes most recently used.
    bool get(const Key& key, Value& out) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        lru_.splice(lru_.begin(), lru_, it->second);
        out = it->second->second;
        return true;
    }

    std::optional<Value> find(const Key& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        lru_.splice(lru_.begin(), lru_, it->second);
        return it->second->second;
    }

    // Inserts or updates `key`; evicts least recently used entries over capacity.
    void put(const Key& key, const Value& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (auto it = map_.find(key); it != map_.end()) {
            it->second->second = value;
            lru_.splice(lru_.begin(), lru_, it->second);
            return;
        }
        lru_.emplace_front(key, value);
        map_.emplace(key, lru_.begin());
        while (lru_.size() > capacity_) {
            map_.erase(lru_.back().first);
            lru_.pop_back();
        }
    }

    bool erase(const Key& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        lru_.erase(it->second);
        map_.erase(it);
        return true;
    }

    bool contains(const Key& key) const {  // membership without promoting recency
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.find(key) != map_.end();
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return lru_.size();
    }

    bool empty() const { return size() == 0; }

    std::vector<Key> snapshot_lru_first() const {  // least recently used first
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<Key> keys;
        keys.reserve(lru_.size());
        for (auto it = lru_.rbegin(); it != lru_.rend(); ++it) keys.push_back(it->first);
        return keys;
    }

private:
    using List = std::list<std::pair<Key, Value>>;
    std::size_t capacity_;
    mutable std::mutex mutex_;
    List lru_;  // front() == most recently used
    std::unordered_map<Key, List::iterator> map_;
};

template <typename T>
std::vector<T> vec(std::initializer_list<T> xs) { return std::vector<T>(xs); }

static void test_eviction_order() {
    LruCache<int, std::string> c(3);
    c.put(1, "one"); c.put(2, "two"); c.put(3, "three");
    assert(c.snapshot_lru_first() == vec<int>({1, 2, 3}));
    std::string v;
    assert(c.get(1, v) && v == "one");                       // touch key 1 -> MRU
    assert(c.snapshot_lru_first() == vec<int>({2, 3, 1}));
    c.put(4, "four");                                        // evicts LRU key 2
    assert(c.size() == 3 && !c.contains(2));
    assert(c.contains(1) && c.contains(3) && c.contains(4));
    assert(c.snapshot_lru_first() == vec<int>({3, 1, 4}));
}

static void test_update_existing_key() {
    LruCache<std::string, int> c(2);
    c.put("a", 1); c.put("b", 2);
    c.put("a", 11);                                          // update: no growth/eviction
    assert(c.size() == 2 && c.contains("a") && c.contains("b"));
    int got = 0;
    assert(c.get("a", got) && got == 11);
    assert(c.find("b").value() == 2);
    c.put("c", 3);                                           // "a" is MRU, so "b" dies
    assert(c.size() == 2 && !c.contains("b"));
    assert(c.contains("a") && c.contains("c"));
}

static void test_erase() {
    LruCache<int, int> c(4);
    for (int i = 1; i <= 4; ++i) c.put(i, i * 10);
    assert(c.size() == 4 && !c.empty());
    assert(!c.erase(99));
    assert(c.erase(3) && !c.contains(3) && c.size() == 3);
    int v = 0;
    assert(!c.get(3, v));                                    // erased key is a miss
    c.put(3, 30);
    assert(c.size() == 4 && c.contains(3));
    assert(c.snapshot_lru_first() == vec<int>({1, 2, 4, 3}));
    for (int i = 1; i <= 4; ++i) assert(c.erase(i));
    assert(c.empty() && c.snapshot_lru_first().empty());
}

static void test_edge_cases() {
    bool threw = false;
    try { LruCache<int, int> bad(0); } catch (const std::invalid_argument&) { threw = true; }
    assert(threw);
    LruCache<int, int> one(1);
    one.put(1, 1);
    one.put(2, 2);
    assert(one.size() == 1 && !one.contains(1) && one.contains(2));
    assert(!one.get(2, *(new int)) || true);  // no-op sanity (avoid unused warnings)
}

static void test_concurrent_access() {
    constexpr std::size_t kCapacity = 16;
    constexpr int kKeys = 200;
    LruCache<int, int> cache(kCapacity);
    std::atomic<int> hits{0};
    std::array<std::thread, 4> workers{};

    for (std::size_t t = 0; t < workers.size(); ++t) {
        workers[t] = std::thread([&cache, &hits, t] {
            for (int i = 0; i < 5000; ++i) {
                const int key = static_cast<int>((t * 31 + i * 17) % kKeys);
                switch (i % 5) {
                    case 0: case 1:
                        cache.put(key, key * key);
                        break;
                    case 2: case 3: {
                        int v = 0;
                        if (cache.get(key, v)) {
                            assert(v == key * key);
                            hits.fetch_add(1, std::memory_order_relaxed);
                        }
                        break;
                    }
                    default:
                        cache.erase(key);
                        break;
                }
                if (i % 1000 == 0) {                         // concurrent invariant check
                    auto snap = cache.snapshot_lru_first();
                    assert(snap.size() <= kCapacity);
                    for (std::size_t j = 1; j < snap.size(); ++j) assert(snap[j - 1] != snap[j]);
                    assert(cache.size() <= kCapacity);
                }
            }
        });
    }
    for (auto& w : workers) w.join();

    assert(cache.size() <= kCapacity && hits.load() > 0);
    for (int k = 0; k < static_cast<int>(kCapacity); ++k) cache.put(k, k);
    assert(cache.size() == kCapacity && cache.contains(kCapacity - 1));
}

int main() {
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_edge_cases();
    test_concurrent_access();
    std::puts("All LruCache tests passed.");
    return 0;
}
