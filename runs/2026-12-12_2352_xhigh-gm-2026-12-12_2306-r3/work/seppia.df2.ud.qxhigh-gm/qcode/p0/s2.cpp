// Thread-safe fixed-capacity LRU cache. Build and run:
//   g++ -std=c++17 -O2 -pthread lru_cache.cpp && ./a.out
#include <cassert>
#include <cstddef>
#include <cstdio>
#include <list>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// A single mutex guards the whole cache, so instances are safe to share between
// threads. Entries live in a list ordered most-recently-used first; a hash map
// maps every key to its list iterator, making get/put/erase O(1).
template <typename K, typename V>
class LRUCache {
public:
    using Size = std::size_t;
    struct Stats { Size gets = 0, hits = 0, evictions = 0, erases = 0; };

    explicit LRUCache(Size capacity) : cap_(capacity) {
        if (capacity == 0) throw std::invalid_argument("LRUCache: capacity must be > 0");
    }
    LRUCache(const LRUCache&) = delete;
    LRUCache& operator=(const LRUCache&) = delete;

    // Fetch a value and mark the key most-recently-used; false when key is absent.
    bool get(const K& key, V& out) {
        std::lock_guard<std::mutex> lk(mu_);
        ++gets_;
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        ++hits_;
        nodes_.splice(nodes_.begin(), nodes_, it->second);  // iterators survive splice
        out = it->second->second;
        return true;
    }

    // Read-only lookup; deliberately does not disturb the recency order.
    std::optional<V> find(const K& key) const {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return {};
        return it->second->second;
    }

    // Insert or overwrite; overwriting refreshes recency and never evicts.
    void put(const K& key, V value) {
        std::lock_guard<std::mutex> lk(mu_);
        if (auto it = index_.find(key); it != index_.end()) {
            it->second->second = std::move(value);
            nodes_.splice(nodes_.begin(), nodes_, it->second);
            return;
        }
        if (nodes_.size() == cap_) {            // drop the least-recently-used tail
            index_.erase(nodes_.back().first);
            nodes_.pop_back();
            ++evictions_;
        }
        nodes_.emplace_front(key, std::move(value));
        index_.emplace(key, nodes_.begin());
    }

    // Remove a key; returns true when the key was present.
    bool erase(const K& key) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        nodes_.erase(it->second);
        index_.erase(it);
        ++erases_;
        return true;
    }

    bool contains(const K& key) const {
        std::lock_guard<std::mutex> lk(mu_);
        return index_.find(key) != index_.end();
    }

    // Keys ordered most-recently-used first.
    std::vector<K> keys() const {
        std::lock_guard<std::mutex> lk(mu_);
        std::vector<K> out;
        out.reserve(nodes_.size());
        for (const auto& n : nodes_) out.push_back(n.first);
        return out;
    }

    Size size() const { std::lock_guard<std::mutex> lk(mu_); return index_.size(); }
    Size capacity() const { return cap_; }
    Stats stats() const {
        std::lock_guard<std::mutex> lk(mu_);
        return Stats{gets_, hits_, evictions_, erases_};
    }

private:
    using Node = std::pair<K, V>;
    Size cap_;
    Size gets_ = 0, hits_ = 0, evictions_ = 0, erases_ = 0;
    mutable std::mutex mu_;
    std::list<Node> nodes_;                    // front == most recently used
    std::unordered_map<K, typename std::list<Node>::iterator> index_;
};

static void test_get_and_update() {
    LRUCache<int, std::string> c(2);
    c.put(1, "a"); c.put(2, "b");
    std::string v;
    assert(c.get(1, v) && v == "a");
    assert(!c.get(99, v));
    assert(c.find(2).value() == "b" && c.find(7) == std::nullopt);
    c.put(1, "A");                     // overwrite: refresh recency, no eviction
    assert(c.size() == 2 && c.stats().evictions == 0);
    assert(c.keys() == (std::vector<int>{1, 2}));
    assert(c.get(1, v) && v == "A");
    c.put(3, "c");                     // 2 is now the least-recently-used entry
    assert(!c.contains(2) && c.size() == 2 && (c.keys() == (std::vector<int>{3, 1})));
    assert(c.stats().evictions == 1 && c.stats().gets == 3 && c.stats().hits == 2);
}

static void test_eviction_order() {
    LRUCache<int, std::string> c(3);
    c.put(1, "one"); c.put(2, "two"); c.put(3, "three");
    assert(c.keys() == (std::vector<int>{3, 2, 1}));   // 1 is the oldest entry
    std::string v;
    assert(c.get(1, v) && v == "one");                 // 1 becomes the newest
    assert(c.keys() == (std::vector<int>{1, 3, 2}));
    c.put(4, "four");                                  // evicts 2 (LRU)
    assert(!c.contains(2) && c.size() == 3 && (c.keys() == (std::vector<int>{4, 1, 3})));
    assert(c.get(3, v));                               // 3 becomes the newest
    c.put(5, "five");                                  // evicts 1 (LRU)
    assert(!c.contains(1) && c.find(3).value() == "three");
    assert(c.keys() == (std::vector<int>{5, 3, 4}));
    assert(c.stats().evictions == 2 && c.stats().gets == 2 && c.stats().hits == 2);
}

static void test_erase() {
    LRUCache<int, int> c(3);
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    assert(!c.erase(42));                               // absent key
    assert(c.erase(2) && !c.contains(2) && c.size() == 2);
    assert(c.keys() == (std::vector<int>{3, 1}));
    c.put(4, 4);                                       // room left: no eviction yet
    assert(c.keys() == (std::vector<int>{4, 3, 1}) && c.stats().evictions == 0);
    c.put(5, 5); c.put(6, 6);                          // evicts 1, then 3
    assert(!c.contains(1) && !c.contains(3) && c.stats().evictions == 2);
    assert(c.keys() == (std::vector<int>{6, 5, 4}) && c.size() == c.capacity());
    assert(c.erase(4) && !c.erase(4) && c.size() == 2); // second erase fails
}

static void test_capacity_one_and_validation() {
    LRUCache<int, int> c(1);
    c.put(7, 70); c.put(8, 80);                        // 7 is evicted immediately
    assert(c.size() == 1 && !c.contains(7) && c.find(8).value() == 80);
    c.put(8, 88);                                     // overwrite: still one eviction
    assert(c.size() == 1 && c.stats().evictions == 1);
    bool threw = false;
    try { [[maybe_unused]] LRUCache<int, int> zero(0); }
    catch (const std::invalid_argument&) { threw = true; }
    assert(threw);
}

// Four threads share one cache. Their key ranges are disjoint and value == key,
// so every surviving entry must still map to itself under heavy contention.
static void test_four_concurrent_threads() {
    constexpr int kThreads = 4, kKeys = 100, kIters = 20000;
    LRUCache<int, int> c(256);                         // 400 distinct keys, 256 slots
    std::vector<std::thread> pool;
    pool.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t) {
        pool.emplace_back([&c, t] {
            for (int i = 0; i < kIters; ++i) {
                const int key = t * 1000 + i % kKeys;
                c.put(key, key);
                if (i % 3 == 0) { int out = -1; assert(c.get(key, out) && out == key); }
                if (i % 53 == 0) c.erase(t * 1000 + 9);     // concurrent erases
                if (i % 97 == 0) assert(c.keys().size() <= c.capacity());
            }
        });
    }
    for (auto& th : pool) th.join();
    assert(c.size() <= c.capacity() && c.size() == c.keys().size());
    for (int k : c.keys()) assert(c.find(k).value() == k);
    const auto s = c.stats();
    assert(s.gets > 0 && s.hits <= s.gets && s.evictions > 0 && s.erases > 0);
}

int main() {
    test_get_and_update();
    test_eviction_order();
    test_erase();
    test_capacity_one_and_validation();
    test_four_concurrent_threads();
    std::puts("all LRU cache tests passed");
    return 0;
}
