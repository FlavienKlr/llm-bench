// Thread-safe LRU cache template with unit tests. C++17, single file.
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iostream>
#include <iterator>
#include <list>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// LRU cache: front of items_ is the least recently used entry. Every operation
// (including get, which refreshes recency) holds the mutex exclusively.
template <typename Key, typename Value>
class LRUCache {
  public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    LRUCache(const LRUCache&) = delete;
    LRUCache& operator=(const LRUCache&) = delete;

    bool get(const Key& key, Value& out) {
        std::lock_guard<std::mutex> guard(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        items_.splice(items_.end(), items_, it->second);   // mark most recent
        out = it->second->second;
        return true;
    }

    void put(const Key& key, const Value& value) {
        std::lock_guard<std::mutex> guard(mu_);
        if (capacity_ == 0) return;
        if (auto it = index_.find(key); it != index_.end()) {
            it->second->second = value;              // update in place
            items_.splice(items_.end(), items_, it->second);
            return;
        }
        while (index_.size() >= capacity_) {         // evict least recent
            const Key victim = items_.front().first;
            items_.pop_front();
            index_.erase(victim);
        }
        items_.push_back(std::make_pair(key, value));
        index_.emplace(key, std::prev(items_.end()));
    }

    bool erase(const Key& key) {
        std::lock_guard<std::mutex> guard(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        items_.erase(it->second);
        index_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> guard(mu_);
        return index_.size();
    }
    std::size_t capacity() const {
        std::lock_guard<std::mutex> guard(mu_);
        return capacity_;
    }
    std::vector<Key> keysLRUToMRU() const {
        std::lock_guard<std::mutex> guard(mu_);
        std::vector<Key> keys;
        keys.reserve(items_.size());
        for (const auto& node : items_) keys.push_back(node.first);
        return keys;
    }

    // Map/list agreement plus the capacity bound; used by the concurrency test.
    bool consistent() const {
        std::lock_guard<std::mutex> guard(mu_);
        if (items_.size() != index_.size() || items_.size() > capacity_) return false;
        for (const auto& node : items_) {
            auto it = index_.find(node.first);
            if (it == index_.end() || it->second->first != node.first) return false;
            if (it->second->second != node.second) return false;
        }
        return true;
    }

  private:
    using Items = std::list<std::pair<Key, Value>>;

    const std::size_t capacity_;
    mutable std::mutex mu_;
    Items items_;                                   // front = LRU, back = MRU
    std::unordered_map<Key, typename Items::iterator> index_;
};

// Deterministic mixed workload: puts, gets and erases over keys 0..63.
template <typename Cache>
void worker(Cache& cache, std::uint64_t seed, int iters) {
    std::uint64_t state = seed * 6364136223846793005ULL + 1;
    auto next = [&state]() {
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        return static_cast<int>((state >> 33) % 64);
    };
    int value = 0;
    for (int i = 0; i < iters; ++i) {
        const int key = next();
        switch (next() % 5) {
            case 0: case 1: case 2: cache.put(key, key * 100000 + i); break;
            case 3: (void)cache.get(key, value); break;
            default: cache.erase(key); break;
        }
        if ((i & 0xFF) == 0) assert(cache.consistent());
    }
    assert(cache.consistent());
}

int main() {
    LRUCache<int, std::string> c(3);
    std::string s;
    assert(c.size() == 0 && c.capacity() == 3 && !c.get(42, s));
    c.put(1, "one");
    assert(c.get(1, s) && s == "one");
    c.put(2, "two");
    c.put(3, "three");
    assert(c.size() == 3 && c.keysLRUToMRU() == std::vector<int>({1, 2, 3}));

    // Update of an existing key: value changes, size stays, recency refreshes.
    c.put(1, "ONE");
    assert(c.size() == 3 && c.get(1, s) && s == "ONE");
    assert(c.keysLRUToMRU() == std::vector<int>({2, 3, 1}));

    // Eviction picks the least recently used entry.
    c.put(4, "four");
    assert(c.size() == 3 && !c.get(2, s));
    assert(c.keysLRUToMRU() == std::vector<int>({3, 1, 4}));
    c.put(5, "five");                        // 3 is now the oldest
    assert(c.size() == 3 && !c.get(3, s) && c.get(5, s) && s == "five");

    // get() promotes, so a recently read key survives eviction.
    LRUCache<int, int> d(2);
    int v = 0;
    d.put(1, 10);
    d.put(2, 20);
    assert(d.get(1, v) && v == 10);
    d.put(3, 30);                            // 2 is evicted, not 1
    assert(!d.get(2, v) && d.get(1, v) && d.get(3, v));
    assert(d.keysLRUToMRU() == std::vector<int>({1, 3}));

    // erase
    assert(d.erase(1) && !d.erase(1) && d.size() == 1 && !d.get(1, v));
    d.put(4, 40);
    d.put(5, 50);                            // evicts 3 to stay at capacity 2
    assert(d.keysLRUToMRU() == std::vector<int>({4, 5}) && d.consistent());

    // Degenerate capacities.
    LRUCache<int, int> one(1);
    one.put(1, 1);
    one.put(2, 2);
    assert(one.size() == 1 && !one.get(1, v) && one.get(2, v));
    one.put(2, 7);                           // update beats eviction
    assert(one.size() == 1 && one.get(2, v) && v == 7);
    LRUCache<int, int> none(0);
    none.put(1, 1);
    assert(none.size() == 0 && !none.get(1, v));

    // Four threads racing on one cache.
    LRUCache<int, int> hot(16);
    constexpr int kIters = 5000;
    std::vector<std::thread> threads;
    threads.reserve(4);
    for (int t = 0; t < 4; ++t)
        threads.emplace_back(worker<LRUCache<int, int>>, std::ref(hot),
                             static_cast<std::uint64_t>(t + 1), kIters);
    for (auto& t : threads) t.join();
    assert(hot.size() <= hot.capacity() && hot.consistent());
    for (int key : hot.keysLRUToMRU()) {
        assert(hot.get(key, v));
        assert(v / 100000 == key && v % 100000 < kIters);  // value matches key
    }
    hot.put(1000, 1);
    assert(hot.get(1000, v) && v == 1 && hot.consistent());

    std::cout << "all tests passed\n";
    return 0;
}
