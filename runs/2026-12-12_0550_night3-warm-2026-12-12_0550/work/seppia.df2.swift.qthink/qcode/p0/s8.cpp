#include <atomic>
#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Thread-safe LRU cache: items_ is the usage list (front() == most recently used),
// map_ maps key -> list iterator (list iterators are stable across splices/inserts).
template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {
        if (capacity == 0) throw std::invalid_argument("LRUCache: capacity must be > 0");
    }
    LRUCache(const LRUCache&) = delete;
    LRUCache& operator=(const LRUCache&) = delete;

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> g(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        items_.splice(items_.begin(), items_, it->second);   // promote to MRU
        return it->second->second;
    }

    bool contains(const K& key) const {
        std::lock_guard<std::mutex> g(mu_);
        return map_.find(key) != map_.end();
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> g(mu_);
        if (auto it = map_.find(key); it != map_.end()) {     // update existing key
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        if (items_.size() >= capacity_) {                      // evict least recently used
            map_.erase(std::prev(items_.end())->first);
            items_.pop_back();
        }
        items_.emplace_front(key, value);
        map_.emplace(key, items_.begin());
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> g(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const { std::lock_guard<std::mutex> g(mu_); return map_.size(); }
    std::size_t capacity() const { return capacity_; }
    bool empty() const { return size() == 0; }
    void clear() { std::lock_guard<std::mutex> g(mu_); items_.clear(); map_.clear(); }

    std::vector<K> snapshotKeysMRUtoLRU() const {              // inspection helper for tests
        std::lock_guard<std::mutex> g(mu_);
        std::vector<K> out;
        out.reserve(items_.size());
        for (const auto& kv : items_) out.push_back(kv.first);
        return out;
    }

private:
    using Item = std::pair<K, V>;
    using ListIter = typename std::list<Item>::iterator;
    std::list<Item> items_;
    std::unordered_map<K, ListIter> map_;
    std::size_t capacity_;
    mutable std::mutex mu_;
};

static void test_eviction_order() {
    LRUCache<int, int> c(3);
    c.put(1, 10); c.put(2, 20); c.put(3, 30);
    assert(c.size() == 3 && c.capacity() == 3);
    assert(c.get(1).value() == 10);              // 1 becomes MRU, 2 becomes LRU
    c.put(4, 40);                                // must evict 2
    assert(c.size() == 3 && !c.contains(2));
    assert(c.contains(1) && c.contains(3) && c.contains(4));
    assert((c.snapshotKeysMRUtoLRU() == std::vector<int>{4, 3, 1}));
}

static void test_update_existing_key() {
    LRUCache<int, std::string> c(2);
    c.put(7, "a"); c.put(8, "b");
    c.put(7, "c");                               // update: no growth, no eviction
    assert(c.size() == 2 && c.get(7).value_or("") == "c");
    assert((c.snapshotKeysMRUtoLRU() == std::vector<int>{7, 8}));
    c.put(9, "d");                               // now full -> evicts LRU (8)
    assert(c.size() == 2 && !c.contains(8) && c.contains(7) && c.contains(9));
}

static void test_erase_and_capacity_one() {
    LRUCache<int, int> c(4);
    for (int i = 0; i < 4; ++i) c.put(i, i * i);
    assert(c.erase(2) && !c.contains(2) && c.size() == 3);
    assert(!c.erase(2) && c.size() == 3 && c.get(99) == std::nullopt);
    c.put(5, 25);
    assert(c.get(5).value() == 25 && c.size() == 4);
    c.clear();
    assert(c.empty() && c.size() == 0 && !c.contains(5));
    LRUCache<char, int> one(1);
    one.put('a', 1); one.put('b', 2);
    assert(one.size() == 1 && !one.contains('a') && one.get('b').value() == 2);
    one.put('b', 3);
    assert(one.size() == 1 && one.get('b').value() == 3);
}

static void test_concurrent_access() {
    constexpr int kCap = 64, kKeys = 200, kIters = 20000;
    LRUCache<int, int> cache(kCap);
    for (int i = 0; i < kKeys; ++i) cache.put(i, i * 3);       // prime
    std::atomic<long> hits{0}, erases{0};
    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t) {
        threads.emplace_back([&cache, &hits, &erases, t] {
            std::mt19937 rng(0xC0FFEEu + static_cast<unsigned>(t));
            for (int i = 0; i < kIters; ++i) {
                int key = static_cast<int>(rng() % kKeys);
                switch (rng() % 3) {
                    case 0: if (cache.get(key)) hits.fetch_add(1); break;
                    case 1: cache.put(key, key * 3); break;
                    default: if (cache.erase(key)) erases.fetch_add(1); break;
                }
            }
        });
    }
    for (auto& th : threads) th.join();
    assert(cache.size() <= static_cast<std::size_t>(kCap) && hits.load() > 0);
    for (int k = 0; k < kKeys; ++k) {                          // values stay consistent
        auto v = cache.get(k);
        assert(v == std::nullopt || v.value() == k * 3);
    }
    cache.put(100000, 300000);
    assert(cache.get(100000).value() == 300000);
}

int main() {
    test_eviction_order();
    test_update_existing_key();
    test_erase_and_capacity_one();
    test_concurrent_access();
    assert(([] { try { LRUCache<int, int> z(0); return false; } catch (...) { return true; } }()));
    assert((LRUCache<int, int>(5).empty()));
    return 0;
}
