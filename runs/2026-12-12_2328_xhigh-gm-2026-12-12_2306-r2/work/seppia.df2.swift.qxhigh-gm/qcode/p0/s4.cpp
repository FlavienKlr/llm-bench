// Thread-safe LRU cache (C++17) with unit tests. Build: g++ -std=c++17 -pthread -O2
#include <array>
#include <atomic>
#include <cassert>
#include <cstddef>
#include <iostream>
#include <list>
#include <mutex>
#include <optional>
#include <random>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Front of order_ == most recently used, back == least recently used (eviction victim).
template <typename K, typename V>
class LruCache {
public:
    using Order = std::list<std::pair<K, V>>;

    explicit LruCache(std::size_t capacity = 8) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second);  // hit refreshes recency
        return std::optional<V>(it->second->second);
    }

    bool contains(const K& key) const {
        std::lock_guard<std::mutex> lk(mu_);
        return index_.find(key) != index_.end();
    }

    // Inserts or updates; evicts least-recently-used entries beyond capacity.
    void put(K key, V value) {
        if (capacity_ == 0) return;
        std::lock_guard<std::mutex> lk(mu_);
        if (auto it = index_.find(key); it != index_.end()) {
            it->second->second = std::move(value);
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        order_.emplace_front(std::move(key), std::move(value));
        index_.emplace(order_.front().first, order_.begin());
        while (index_.size() > capacity_) {
            index_.erase(order_.back().first);
            order_.pop_back();
        }
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        order_.erase(it->second);
        index_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lk(mu_);
        return index_.size();
    }

    std::vector<K> lruOrder() const {  // MRU first (test helper)
        std::lock_guard<std::mutex> lk(mu_);
        std::vector<K> out;
        out.reserve(order_.size());
        for (const auto& kv : order_) out.push_back(kv.first);
        return out;
    }

private:
    std::size_t capacity_;
    mutable std::mutex mu_;
    Order order_;
    std::unordered_map<K, typename Order::iterator> index_;
};

int main() {
    // ---- basic put / get / miss ----
    {
        LruCache<int, std::string> c(2);
        assert(c.size() == 0);
        assert(!c.get(7).has_value());
        c.put(1, "one");
        assert(c.size() == 1 && *c.get(1) == "one");
        LruCache<int, int> zero(0);
        zero.put(1, 1);
        assert(zero.size() == 0);
    }

    // ---- eviction order ----
    {
        LruCache<int, int> c(3);
        for (int k = 1; k <= 3; ++k) c.put(k, k * 10);
        assert(c.lruOrder() == std::vector<int>{3, 2, 1});
        assert(*c.get(1) == 10);                       // 1 becomes MRU
        assert(c.lruOrder() == std::vector<int>{1, 3, 2});
        c.put(4, 40);                                  // evicts LRU (2)
        assert(c.size() == 3 && !c.contains(2));
        assert(c.lruOrder() == std::vector<int>{4, 1, 3});
        c.put(5, 50);                                  // evicts 3
        assert(c.lruOrder() == std::vector<int>{5, 4, 1});
    }

    // ---- updating an existing key does not grow the cache ----
    {
        LruCache<int, std::string> c(2);
        c.put(1, "one");
        c.put(2, "two");
        c.put(1, "uno");
        assert(c.size() == 2);
        assert(*c.get(1) == "uno" && *c.get(2) == "two");
        c.put(2, "dos");                               // update makes 2 MRU
        assert(c.size() == 2 && c.lruOrder() == std::vector<int>{2, 1});
        c.put(3, "three");                             // now 1 is evicted
        assert(!c.contains(1) && c.contains(2) && c.contains(3));
    }

    // ---- erase ----
    {
        LruCache<int, int> c(3);
        c.put(1, 1); c.put(2, 2); c.put(3, 3);
        assert(c.erase(2) && !c.contains(2) && c.size() == 2);
        assert(!c.erase(2) && !c.erase(99));
        assert(c.lruOrder() == std::vector<int>{3, 1});
        assert(!c.erase(2) && c.erase(1) && c.size() == 1);
        assert(*c.get(3) == 3);
    }

    // ---- concurrent access from 4 threads ----
    {
        constexpr int kThreads = 4, kOps = 20000, kKeys = 300, kCap = 64;
        LruCache<int, int> shared(kCap);
        std::atomic<long> ops{0};
        std::array<std::thread, kThreads> workers;
        for (int t = 0; t < kThreads; ++t) {
            workers[t] = std::thread([&shared, &ops, t] {
                std::mt19937 rng(0xC0FFEEu + static_cast<unsigned>(t));
                for (int i = 0; i < kOps; ++i) {
                    const int key = static_cast<int>(rng() % kKeys);
                    switch (rng() % 10) {
                        case 0: case 1: case 2: shared.put(key, key * 1000 + t); break;
                        case 3: case 4: case 5: shared.get(key); break;
                        case 6: shared.erase(key); break;
                        default: shared.contains(key); break;
                    }
                    ops.fetch_add(1, std::memory_order_relaxed);
                }
            });
        }
        for (auto& w : workers) w.join();
        assert(ops.load() == static_cast<long>(kThreads) * kOps);
        assert(shared.size() <= static_cast<std::size_t>(kCap));
        shared.put(999999, 42);
        assert(*shared.get(999999) == 42 && shared.size() <= static_cast<std::size_t>(kCap));
    }

    std::cout << "all LruCache tests passed\n";
    return 0;
}
