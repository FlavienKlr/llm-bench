// Thread-safe LRU cache with capacity eviction + self-contained unit tests.
// Build: g++ -std=c++17 -O2 -pthread -o lru lru.cpp && ./lru
#include <atomic>
#include <cassert>
#include <cstddef>
#include <iostream>
#include <list>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename K, typename V>
class LRUCache {
public:
    using List = std::list<std::pair<K, V>>;  // front = least recently used

    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}
    LRUCache(const LRUCache&) = delete;
    LRUCache& operator=(const LRUCache&) = delete;

    // False if the key is absent; otherwise stores the value and refreshes recency.
    bool get(const K& key, V& out) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        list_.splice(list_.begin(), list_, it->second);  // O(1) promote to MRU
        out = it->second->second;
        return true;
    }

    // Insert or overwrite; evict the least recently used entry when over capacity.
    void put(const K& key, const V& value) {
        if (capacity_ == 0) return;
        std::lock_guard<std::mutex> lock(mu_);
        auto it = index_.find(key);
        if (it != index_.end()) {                 // update in place
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        if (index_.size() >= capacity_) {        // list_.back() == LRU victim
            index_.erase(list_.back().first);
            list_.pop_back();
            ++evictions_;
        }
        list_.emplace_front(key, value);
        index_.emplace(key, list_.begin());
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        list_.erase(it->second);
        index_.erase(it);
        return true;
    }

    bool contains(const K& key) { V tmp; return get(key, tmp); }
    std::size_t size() const { std::lock_guard<std::mutex> l(mu_); return index_.size(); }
    std::size_t capacity() const { return capacity_; }
    std::size_t evictions() const { std::lock_guard<std::mutex> l(mu_); return evictions_; }
    std::vector<K> keysLRUToMRU() const {       // snapshot, used by the tests
        std::lock_guard<std::mutex> l(mu_);
        std::vector<K> out;
        out.reserve(list_.size());
        for (const auto& kv : list_) out.push_back(kv.first);
        return out;
    }

private:
    const std::size_t capacity_;
    mutable std::mutex mu_;
    List list_;
    std::unordered_map<K, typename List::iterator> index_;
    std::size_t evictions_ = 0;
};

int main() {
    // 1) Eviction order: a get() counts as a use, so the oldest key leaves first.
    {
        LRUCache<int, int> c(3);
        int v = 0;
        c.put(1, 100); c.put(2, 200); c.put(3, 300);
        assert(c.get(1, v) && v == 100);                 // 1 is now the newest
        assert(c.size() == 3 && c.evictions() == 0);
        c.put(4, 400);                                   // evicts 2, keeps 1
        assert(c.evictions() == 1 && !c.contains(2));
        assert((c.keysLRUToMRU() == std::vector<int>{3, 1, 4}));
        c.put(5, 500);                                   // evicts 3
        assert((c.keysLRUToMRU() == std::vector<int>{1, 4, 5}));
        assert(c.get(1, v) && v == 100);
        assert(c.get(4, v) && v == 400);
        assert(c.get(5, v) && v == 500);
        assert(c.size() == 3);
    }

    // 2) Updating a key replaces its value, does not evict, and refreshes recency.
    {
        LRUCache<std::string, int> c(2);
        int v = 0;
        c.put("a", 1); c.put("b", 2);
        c.put("a", 11);
        assert(c.size() == 2 && c.evictions() == 0);
        assert(c.get("a", v) && v == 11);
        assert((c.keysLRUToMRU() == std::vector<std::string>{"b", "a"}));
        c.put("a", 12);   // "a" is now protected from the next eviction
        c.put("c", 3);    // evicts "b"
        assert(c.evictions() == 1);
        assert(!c.contains("b") && c.contains("a") && c.contains("c"));
        assert(c.get("a", v) && v == 12 && c.get("c", v) && v == 3);
    }

    // 3) Erase frees a slot; erasing an unknown key is a no-op returning false.
    {
        LRUCache<int, int> c(4);
        for (int i = 0; i < 4; ++i) c.put(i, i * i);
        assert(c.size() == 4 && c.contains(2));
        assert(!c.erase(99) && c.size() == 4);
        assert(c.erase(2) && c.size() == 3 && !c.contains(2));
        assert(!c.erase(2));
        int v = 0;
        assert(c.get(3, v) && v == 9);
        c.put(10, 100); c.put(11, 121);
        assert(c.size() == 4 && c.evictions() == 1);
        assert(!c.contains(0));  // 0 was the least recently used entry
        assert(c.contains(1) && c.contains(3) && c.contains(10) && c.contains(11));
    }

    // 4) Zero capacity stays empty rather than growing or crashing.
    {
        LRUCache<int, int> c(0);
        int v = 0;
        c.put(1, 1);
        assert(c.size() == 0 && !c.get(1, v) && !c.contains(1) && !c.erase(1));
        assert(c.keysLRUToMRU().empty());
    }

    // 5) Four threads doing mixed get/put/erase: values and invariants stay consistent.
    {
        const int kCap = 64, kKeys = 400, kIters = 5000, kThreads = 4;
        LRUCache<int, int> c(static_cast<std::size_t>(kCap));
        std::atomic<long long> hits{0}, misses{0};
        std::vector<std::thread> threads;
        for (int t = 0; t < kThreads; ++t) {
            threads.emplace_back([&c, &hits, &misses, kKeys, kIters, t] {
                std::mt19937 rng(1234u + static_cast<unsigned>(t));
                for (int i = 0; i < kIters; ++i) {
                    const int key = static_cast<int>(rng() % static_cast<unsigned>(kKeys));
                    switch (rng() % 3) {
                        case 0: c.erase(key); break;
                        case 1: {
                            int v = 0;
                            if (c.get(key, v)) { ++hits; assert(v == key); }
                            else { ++misses; }
                            break;
                        }
                        default: c.put(key, key); break;
                    }
                }
            });
        }
        for (std::thread& th : threads) th.join();
        assert(c.size() > 0 && c.size() <= static_cast<std::size_t>(kCap));
        assert(c.capacity() == static_cast<std::size_t>(kCap));
        assert(c.evictions() > 0 && hits > 0 && misses > 0);
        for (int key : c.keysLRUToMRU()) {
            int v = -1;
            assert(c.get(key, v) && v == key);  // every survivor still maps to its key
        }
    }

    std::cout << "all tests passed\n";
    return 0;
}
