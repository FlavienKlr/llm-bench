// Thread-safe LRU cache (C++17). Build & run:
//   g++ -std=c++17 -O2 -pthread lru_cache.cpp && ./a.out
#include <atomic>
#include <cassert>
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
class LruCache {
public:
    using List = std::list<std::pair<Key, Value>>;  // front() == most recently used

    explicit LruCache(std::size_t capacity) : capacity_(capacity) {}

    LruCache(const LruCache&) = delete;
    LruCache& operator=(const LruCache&) = delete;

    // Hit: copy value into *out, mark entry MRU, return true. Miss: return false.
    bool get(const Key& key, Value& out) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        entries_.splice(entries_.begin(), entries_, it->second);
        out = it->second->second;
        return true;
    }

    // Insert or update; evict least-recently-used entries while over capacity.
    void put(const Key& key, const Value& value) {
        std::lock_guard<std::mutex> lock(mu_);
        if (capacity_ == 0) return;  // zero capacity stores nothing
        if (auto it = index_.find(key); it != index_.end()) {
            it->second->second = value;
            entries_.splice(entries_.begin(), entries_, it->second);
            return;
        }
        entries_.emplace_front(key, value);
        index_.emplace(key, entries_.begin());
        while (index_.size() > capacity_) {
            index_.erase(entries_.back().first);
            entries_.pop_back();
        }
    }

    bool erase(const Key& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        entries_.erase(it->second);
        index_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mu_);
        return index_.size();
    }

    std::size_t capacity() const { return capacity_; }

    std::vector<Key> order_lru_to_mru() const {
        std::lock_guard<std::mutex> lock(mu_);
        std::vector<Key> keys;
        keys.reserve(entries_.size());
        for (auto it = entries_.rbegin(); it != entries_.rend(); ++it) keys.push_back(it->first);
        return keys;
    }

    // Debug helper: the index and the list must agree exactly.
    bool invariants_ok() const {
        std::lock_guard<std::mutex> lock(mu_);
        if (index_.size() != entries_.size()) return false;
        for (const auto& node : entries_) {
            auto it = index_.find(node.first);
            if (it == index_.end() || &(*(it->second)) != &node) return false;
        }
        return true;
    }

private:
    const std::size_t capacity_;
    mutable std::mutex mu_;
    List entries_;
    std::unordered_map<Key, typename List::iterator> index_;
};

static void test_basic() {
    LruCache<std::string, int> c(3);
    int v = -1;
    assert(c.capacity() == 3 && c.size() == 0);
    assert(!c.get("nope", v));
    c.put("a", 1); c.put("b", 2); c.put("c", 3);
    assert(c.size() == 3 && c.invariants_ok());
    assert(c.get("a", v) && v == 1);
    assert(c.get("c", v) && v == 3);
    assert(!c.get("d", v));
}

static void test_eviction_order() {
    LruCache<int, int> c(3);
    const int keys[3] = {1, 2, 3};
    for (int k : keys) c.put(k, k * 10);
    int v = 0;
    assert(c.get(1, v));                       // order (LRU->MRU) is now 2,3,1
    c.put(4, 40);                              // evicts 2
    assert(c.size() == 3 && !c.get(2, v));
    assert(c.get(1, v) && v == 10);
    assert(c.get(3, v) && v == 30);
    assert(c.get(4, v) && v == 40);
    assert(c.order_lru_to_mru() == std::vector<int>({1, 3, 4}));
    c.put(5, 50);                              // evicts 1
    assert(!c.get(1, v) && c.get(3, v) && c.get(4, v) && c.get(5, v));
    assert(c.order_lru_to_mru() == std::vector<int>({3, 4, 5}));
    assert(c.invariants_ok());
}

static void test_update_existing_key() {
    LruCache<int, int> c(2);
    c.put(1, 100); c.put(2, 200);
    c.put(1, 111);                             // update: no growth, refreshes recency
    int v = 0;
    assert(c.size() == 2 && c.get(1, v) && v == 111);
    c.put(3, 300);                             // 1 was refreshed, so 2 is evicted
    assert(c.size() == 2 && !c.get(2, v));
    assert(c.get(1, v) && v == 111 && c.get(3, v) && v == 300);
    assert(c.order_lru_to_mru() == std::vector<int>({1, 3}));
}

static void test_erase() {
    LruCache<int, int> c(4);
    int v = 0;
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    assert(c.erase(2) && c.size() == 2);
    assert(!c.get(2, v) && !c.erase(2) && !c.erase(999));
    assert(c.get(1, v) && c.get(3, v));
    assert(c.order_lru_to_mru() == std::vector<int>({1, 3}));
    c.put(2, 22);                              // erased keys are reusable
    assert(c.size() == 3 && c.get(2, v) && v == 22 && c.invariants_ok());
}

static void test_zero_capacity() {
    LruCache<int, int> c(0);
    int v = 0;
    c.put(1, 1);
    assert(c.size() == 0 && !c.get(1, v) && !c.erase(1) && c.invariants_ok());
}

static void test_concurrent() {
    constexpr std::size_t kCapacity = 64;
    constexpr int kThreads = 4, kOps = 5000, kKeySpace = 400;
    LruCache<int, int> cache(kCapacity);
    std::atomic<int> bad_values{0};
    std::vector<std::thread> pool;
    pool.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t) {
        pool.emplace_back([&cache, &bad_values, t] {
            for (int i = 0; i < kOps; ++i) {
                const int key = (t * 37 + i * 11) % kKeySpace;  // keys overlap across threads
                switch ((t + i) & 3) {
                    case 0: cache.put(key, key + t); break;
                    case 1: { int v = 0; if (cache.get(key, v) && v < 0) ++bad_values; break; }
                    case 2: cache.erase(key); break;
                    default: assert(cache.size() <= cache.capacity()); break;
                }
            }
        });
    }
    for (std::thread& th : pool) th.join();
    assert(bad_values.load() == 0);
    int v = 0;
    cache.put(-1, 42);
    assert(cache.get(-1, v) && v == 42);
    assert(cache.size() <= kCapacity && cache.size() > 0);
    assert(cache.invariants_ok());
}

int main() {
    test_basic();
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_zero_capacity();
    test_concurrent();
    std::cout << "all LRU cache tests passed\n";
    return 0;
}
