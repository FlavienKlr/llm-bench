// Thread-safe LRU cache (C++17): get / put / erase / clear with capacity-based
// eviction of the least-recently-used entry. Tests use plain assert(); four
// std::threads hammer shared instances. Build without -DNDEBUG.

#include <atomic>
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

template <class K, class V>
class LRUCache {
  public:
    explicit LRUCache(std::size_t capacity = 16) : capacity_(capacity) {}

    // Inserts or updates key; returns true iff an entry was evicted.
    bool put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mu_);
        if (capacity_ == 0) return false;
        if (auto it = index_.find(key); it != index_.end()) {
            it->second->second = value;                        // update in place
            order_.splice(order_.begin(), order_, it->second); // move to MRU
            return false;
        }
        const bool evicted = order_.size() >= capacity_;
        if (evicted) {                          // drop LRU entry at the back
            index_.erase(order_.back().first);
            order_.pop_back();
        }
        order_.emplace_front(key, value);
        index_.emplace(key, order_.begin());
        return evicted;
    }

    std::optional<V> find(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second);
        return it->second->second;
    }

    // Fills out and returns true on hit; out is left untouched on miss.
    bool get(const K& key, V& out) {
        auto hit = find(key);
        if (!hit) return false;
        out = std::move(*hit);
        return true;
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        order_.erase(it->second);
        index_.erase(it);
        return true;
    }

    void clear() {
        std::lock_guard<std::mutex> lock(mu_);
        order_.clear();
        index_.clear();
    }

    std::size_t size() const { std::lock_guard<std::mutex> l(mu_); return order_.size(); }
    std::size_t capacity() const { return capacity_; }
    bool empty() const { return size() == 0; }

    std::vector<K> keys() const {   // MRU first, LRU last (test helper)
        std::lock_guard<std::mutex> lock(mu_);
        std::vector<K> out;
        out.reserve(order_.size());
        for (const auto& kv : order_) out.push_back(kv.first);
        return out;
    }

  private:
    using Node = std::pair<K, V>;
    std::size_t capacity_;
    mutable std::mutex mu_;
    std::list<Node> order_;                                        // front == MRU
    std::unordered_map<K, typename std::list<Node>::iterator> index_;
};

static std::string k(int t, int i) { return "t" + std::to_string(t) + "-" + std::to_string(i); }

// Every key written by the concurrent tests encodes its own value.
static int value_of(const std::string& key) {
    if (key[0] == 'k') return std::stoi(key.substr(1));
    return 1000 + std::stoi(key.substr(1, key.find('-') - 1));
}

static void test_eviction_order_and_updates() {
    LRUCache<std::string, int> c(3);
    assert(c.empty());
    assert(!c.put("A", 1) && !c.put("B", 2) && !c.put("C", 3));   // room left
    assert(c.size() == 3);
    int v = -1;
    c.get("A", v);                       // A becomes MRU, so B is the LRU entry
    assert(v == 1);
    assert(c.put("D", 4));               // now over capacity -> B evicted
    assert((c.keys() == std::vector<std::string>{"D", "A", "C"}));
    assert(!c.get("B", v) && v == 1);    // miss leaves out untouched
    assert(!c.put("A", 11) && c.size() == 3);            // update, no eviction
    c.get("A", v);
    assert(v == 11 && (c.keys() == std::vector<std::string>{"A", "D", "C"}));
    assert(c.put("E", 5));               // evicts C
    assert((c.keys() == std::vector<std::string>{"E", "A", "D"}));
    assert(!c.find("C").has_value() && !c.find("nope").has_value());
}

static void test_erase_and_capacity_edges() {
    LRUCache<std::string, int> c(3);
    c.put("x", 1); c.put("y", 2); c.put("z", 3);
    assert(c.erase("y") && !c.erase("y") && c.size() == 2);
    int v = 99;
    assert(!c.get("y", v) && v == 99);
    assert(c.get("x", v) && v == 1 && c.get("z", v) && v == 3);
    assert((c.keys() == std::vector<std::string>{"z", "x"}));
    c.put("w", 4);                        // size 2 < 3: nothing evicted
    assert(c.size() == 3 && !c.erase("nope"));
    assert((c.keys() == std::vector<std::string>{"w", "z", "x"}));
    c.clear();
    assert(c.empty() && c.keys().empty());
    LRUCache<int, int> zero(0);            // zero capacity stores nothing
    assert(!zero.put(1, 1) && zero.empty());
    LRUCache<int, int> one(1);
    assert(one.put(7, 70) && one.put(8, 80) && one.size() == 1);
    assert((one.keys() == std::vector<int>{8}) && one.capacity() == 1);
}

static void test_concurrent_disjoint_writes() {
    const int T = 4, N = 500;
    LRUCache<std::string, int> c(4 * N * 2);
    std::vector<std::thread> ts;
    for (int t = 0; t < T; ++t)
        ts.emplace_back([&c, t, N] {
            for (int i = 0; i < N; ++i) {
                c.put(k(t, i), 1000 + t);
                int v = -1;
                assert(c.get(k(t, i), v) && v == 1000 + t && c.size() <= c.capacity());
            }
        });
    for (auto& th : ts) th.join();
    assert(c.size() == static_cast<std::size_t>(T * N));  // disjoint keys
    for (int t = 0; t < T; ++t)
        for (int i = 0; i < N; ++i) {
            auto got = c.find(k(t, i));
            assert(got.has_value() && *got == value_of(k(t, i)));
        }
}

static void test_concurrent_churn() {
    const int T = 4, N = 3000, C = 50;
    LRUCache<std::string, int> c(C);
    for (int i = 0; i < 200; ++i) c.put("k" + std::to_string(i), i);
    assert(c.size() == static_cast<std::size_t>(C));
    std::atomic<int> misses{0};
    std::vector<std::thread> ts;
    for (int t = 0; t < T; ++t)
        ts.emplace_back([&c, &misses, t, N] {
            for (int i = 0; i < N; ++i) {
                const int slot = (t * 7 + i) % 200;
                const std::string key = (i % 3 == 0) ? k(t, i) : "k" + std::to_string(slot);
                int v = -1;
                if (!c.get(key, v)) ++misses; else assert(v == value_of(key));
                if (i % 11 == 0) c.erase("k" + std::to_string(slot));
                if (i % 17 == 0) c.put(k(t, i), 1000 + t);
                assert(c.size() <= c.capacity());
            }
        });
    for (auto& th : ts) th.join();
    assert(c.size() <= static_cast<std::size_t>(C));
    for (const auto& key : c.keys()) {                     // nothing corrupted
        int v = -1;
        assert(c.get(key, v) && v == value_of(key));
    }
    std::printf("concurrent churn: %d misses\n", misses.load());
}

int main() {
    test_eviction_order_and_updates();
    test_erase_and_capacity_edges();
    test_concurrent_disjoint_writes();
    test_concurrent_churn();
    std::puts("all LRU cache tests passed");
    return 0;
}
