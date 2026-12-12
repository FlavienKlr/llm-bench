// Thread-safe LRU cache (C++17) + unit tests. Build: g++ -std=c++17 -pthread
#include <cassert>
#include <atomic>
#include <cstddef>
#include <iostream>
#include <list>
#include <mutex>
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

    // True if key present; stores value and marks key as most-recently-used.
    bool get(const Key& key, Value& out) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        order_.splice(order_.begin(), order_, it->second.iter);  // head == MRU
        out = it->second.value;
        return true;
    }

    // Inserts or updates; evicts least-recently-used keys if over capacity.
    void put(const Key& key, const Value& value) {
        if (capacity_ == 0) return;
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it != index_.end()) {              // update: no eviction, just reorder
            it->second.value = value;
            order_.splice(order_.begin(), order_, it->second.iter);
            return;
        }
        while (order_.size() >= capacity_) {   // evict from the tail (LRU)
            index_.erase(order_.back());
            order_.pop_back();
        }
        order_.push_front(key);
        index_.emplace(key, Entry{value, order_.begin()});
    }

    // True if a key was removed.
    bool erase(const Key& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        order_.erase(it->second.iter);
        index_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return index_.size();
    }

    std::size_t capacity() const { return capacity_; }

    std::vector<Key> recency() const {          // [0]=MRU ... back=next evicted
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<Key> out;
        out.reserve(order_.size());
        for (const Key& k : order_) out.push_back(k);
        return out;
    }

private:
    struct Entry { Value value; typename std::list<Key>::iterator iter; };
    mutable std::mutex mutex_;
    std::list<Key> order_;
    std::unordered_map<Key, Entry> index_;
    std::size_t capacity_;
};

int main() {
    int v = -1;

    // --- basic get/put ---
    LRUCache<int, int> c(3);
    assert(c.capacity() == 3 && c.size() == 0);
    assert(!c.get(42, v));
    c.put(1, 100); c.put(2, 200); c.put(3, 300);
    assert(c.size() == 3);
    assert((c.recency() == std::vector<int>{3, 2, 1}));
    assert(c.get(1, v) && v == 100);
    assert((c.recency() == std::vector<int>{1, 3, 2}));

    // --- eviction order: least recently used goes first ---
    c.put(4, 400);                       // evicts key 2 (the LRU)
    assert(c.size() == 3);
    assert(!c.get(2, v));
    assert(c.get(3, v) && v == 300);
    assert(c.get(4, v) && v == 400);
    assert((c.recency() == std::vector<int>{4, 3, 1}));
    c.put(5, 500);                       // evicts key 1
    assert(!c.get(1, v) && c.get(5, v) && v == 500 && c.size() == 3);

    // --- updating an existing key (no growth, no eviction) ---
    LRUCache<int, int> u(2);
    u.put(7, 7); u.put(8, 8);
    u.put(7, 77);
    assert(u.size() == 2);
    assert((u.recency() == std::vector<int>{7, 8}));
    assert(u.get(8, v) && v == 8);
    assert(u.get(7, v) && v == 77);

    // --- erase ---
    LRUCache<std::string, int> e(3);
    e.put("a", 1); e.put("b", 2); e.put("c", 3);
    assert(e.erase("b") && e.size() == 2);
    assert(!e.erase("b") && !e.erase("zzz"));
    assert(!e.get("b", v));
    assert((e.recency() == std::vector<std::string>{"a", "c"}));
    e.erase("a");
    e.put("a", 9);
    assert(e.get("a", v) && v == 9 && e.size() == 2);

    // --- zero capacity stores nothing ---
    LRUCache<int, int> z(0);
    z.put(1, 1);
    assert(z.size() == 0 && z.recency().empty() && !z.get(1, v));

    // --- 4 threads hammering one cache ---
    const std::size_t cap = 64, iters = 20000, span = 200;
    LRUCache<int, int> cc(cap);
    std::atomic<long long> ops{0};
    std::vector<std::thread> pool;
    for (int t = 0; t < 4; ++t) {
        pool.emplace_back([&cc, &ops, t, iters, span] {
            for (std::size_t i = 0; i < iters; ++i) {
                int key = static_cast<int>((t * iters + i) % span);
                cc.put(key, key * 10 + t + 1);
                int out = 0;
                if (cc.get(key, out)) assert(out >= 1 && out <= 10 * 200 + 4);
                if (i % 5 == 0) cc.erase(key + 1);
                assert(cc.size() <= cap);
                ops.fetch_add(1, std::memory_order_relaxed);
            }
        });
    }
    for (std::thread& th : pool) th.join();
    assert(ops.load() == 4 * static_cast<long long>(iters));
    assert(cc.size() <= cap && cc.recency().size() == cc.size());
    std::vector<int> live;
    for (int k = 0; k < static_cast<int>(span); ++k)
        if (cc.get(k, v)) live.push_back(k);
    assert(live.size() == cc.size());          // no duplicate/lost entries

    std::cout << "all tests passed\n";
    return 0;
}
