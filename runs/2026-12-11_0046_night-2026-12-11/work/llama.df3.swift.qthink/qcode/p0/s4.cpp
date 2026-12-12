// Thread-safe LRU cache (C++17) with unit tests.
#include <cassert>
#include <atomic>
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
class LruCache {
public:
    explicit LruCache(std::size_t capacity) : capacity_(capacity) {}

    // Returns true and stores the value if the key is present; refreshes recency.
    bool get(const K& key, V& out) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        order_.splice(order_.begin(), order_, it->second);  // front == most recent
        out = it->second->second;
        return true;
    }

    bool contains(const K& key) {  // does not change recency
        std::lock_guard<std::mutex> lock(mu_);
        return index_.count(key) != 0;
    }

    // Inserts or updates; evicts the least-recently-used entry if over capacity.
    void put(const K& key, const V& value) {
        if (capacity_ == 0) return;
        std::lock_guard<std::mutex> lock(mu_);
        auto it = index_.find(key);
        if (it != index_.end()) {
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (order_.size() >= capacity_) {
            index_.erase(order_.back().first);
            order_.pop_back();
        }
        order_.emplace_front(key, value);
        index_.emplace(key, order_.begin());
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        order_.erase(it->second);
        index_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mu_);
        return order_.size();
    }

    std::size_t capacity() const { return capacity_; }

    std::vector<K> recencyOrder() const {  // most -> least recently used
        std::lock_guard<std::mutex> lock(mu_);
        std::vector<K> out;
        out.reserve(order_.size());
        for (const auto& kv : order_) out.push_back(kv.first);
        return out;
    }

private:
    mutable std::mutex mu_;
    std::size_t capacity_;
    std::list<std::pair<K, V>> order_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> index_;
};

static void testEvictionOrder() {
    LruCache<int, std::string> c(3);
    std::string v;
    c.put(1, "one"); c.put(2, "two"); c.put(3, "three");
    assert(c.size() == 3 && c.get(1, v) && v == "one");  // 1 becomes MRU, 2 is LRU
    c.put(4, "four");                                    // evicts 2
    assert(!c.contains(2) && c.contains(1) && c.contains(3) && c.contains(4));
    assert(c.recencyOrder() == std::vector<int>{4, 3, 1});
    c.put(5, "five");                                    // evicts 3
    assert(!c.contains(3) && c.contains(1) && c.contains(4) && c.contains(5));
    assert(c.recencyOrder() == std::vector<int>{5, 4, 1});
}

static void testUpdatesAndErase() {
    LruCache<int, int> c(2);
    std::int32_t v = 0;
    c.put(7, 70);
    assert(c.get(7, v) && v == 70 && c.size() == 1);
    c.put(7, 71);                       // update existing key: no growth, no eviction
    assert(c.size() == 1 && c.get(7, v) && v == 71);
    for (int i = 0; i < 50; ++i) c.put(7, i);
    assert(c.size() == 1);
    c.put(8, 80); c.put(9, 90);         // evicts 7
    assert(!c.contains(7) && c.size() == 2);
    assert(c.erase(8) && !c.erase(8) && !c.erase(404));
    assert(c.size() == 1 && c.get(9, v) && v == 90);
    c.put(7, 70);                       // reinsert after erase, becomes MRU
    assert(c.recencyOrder() == std::vector<int>{7, 9});

    LruCache<int, int> zero(0);         // zero capacity stores nothing
    zero.put(1, 1);
    assert(zero.size() == 0 && !zero.contains(1) && !zero.get(1, v) && !zero.erase(1));
}

static void testConcurrentAccess() {
    constexpr int kThreads = 4, kOps = 20000, kKeys = 256;
    LruCache<int, int> c(64);
    std::vector<std::thread> threads;
    std::atomic<int> ready{0};
    std::atomic<bool> start{false};
    for (int t = 0; t < kThreads; ++t) {
        threads.emplace_back([&c, t, &ready, &start] {
            ready.fetch_add(1);
            while (!start.load(std::memory_order_acquire)) std::this_thread::yield();
            std::mt19937 rng(static_cast<unsigned>(t) * 7919u + 13u);
            for (int i = 0; i < kOps; ++i) {
                const int key = static_cast<int>(rng() % kKeys);
                switch (rng() % 3) {
                    case 0: { int val = 0; c.get(key, val); break; }
                    case 1: c.put(key, key * 100000 + i); break;
                    default: c.erase(key); break;
                }
            }
        });
    }
    while (ready.load() != kThreads) std::this_thread::yield();
    start.store(true, std::memory_order_release);
    for (auto& th : threads) th.join();

    assert(c.size() <= c.capacity());
    for (int key = 0; key < kKeys; ++key) {   // every surviving entry is intact
        int val = 0;
        if (c.get(key, val)) assert(val / 100000 == key);
    }
}

int main() {
    testEvictionOrder();
    testUpdatesAndErase();
    testConcurrentAccess();
    std::cout << "all tests passed\n";
    return 0;
}
