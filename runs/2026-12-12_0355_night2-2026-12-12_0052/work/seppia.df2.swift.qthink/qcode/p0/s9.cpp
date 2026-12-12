// Thread-safe LRU cache with unit tests (C++17). Compile:
//   g++ -std=c++17 -pthread -O2 lru_cache.cpp -o lru && ./lru
#include <cassert>
#include <atomic>
#include <cstddef>
#include <functional>
#include <list>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <class K, class V, class H = std::hash<K>, class Eq = std::equal_to<K>>
class LruCache {
public:
    explicit LruCache(std::size_t capacity) : cap_(capacity) {}
    LruCache(const LruCache&) = delete;
    LruCache& operator=(const LruCache&) = delete;

    // Returns a copy of the value, or nullopt if absent. Promotes the key to MRU.
    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second);  // front == most recently used
        return it->second->second;
    }

    // Inserts or updates; evicts the least recently used entry if over capacity.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lk(mu_);
        if (cap_ == 0u) return;
        if (auto it = index_.find(key); it != index_.end()) {
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (index_.size() >= cap_) {
            index_.erase(order_.back().first);
            order_.pop_back();
        }
        order_.emplace_front(key, value);
        index_.emplace(key, order_.begin());
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        order_.erase(it->second);
        index_.erase(it);
        return true;
    }

    std::size_t size() const { std::lock_guard<std::mutex> lk(mu_); return index_.size(); }
    std::size_t capacity() const { return cap_; }
    bool empty() const { return size() == 0; }
    void clear() { std::lock_guard<std::mutex> lk(mu_); index_.clear(); order_.clear(); }

private:
    mutable std::mutex mu_;
    std::list<std::pair<K, V>> order_;  // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator, H, Eq> index_;
    std::size_t cap_;
};

static void test_eviction_order() {
    LruCache<int, int> c(2);
    c.put(1, 10);
    c.put(2, 20);
    assert(c.size() == 2);
    assert(c.get(1).value() == 10);  // 1 becomes MRU, 2 is now LRU
    c.put(3, 30);                    // evicts 2
    assert(!c.get(2).has_value());
    assert(c.size() == 2);
    assert(c.get(3).value() == 30 && c.get(1).value() == 10);
    c.put(4, 40);                    // 3 was touched last, so 1 is evicted
    assert(!c.get(1).has_value());
    assert(c.get(3).value() == 30 && c.get(4).value() == 40);
}

static void test_update_existing_key() {
    LruCache<std::string, int> c(3);
    c.put("a", 1);
    c.put("b", 2);
    c.put("c", 3);
    c.put("a", 11);                  // update, no growth
    assert(c.size() == 3);
    assert(c.get("a").value() == 11);
    c.put("d", 4);                   // "b" is LRU -> evicted, not "a"
    assert(!c.get("b").has_value());
    assert(c.get("a").value() == 11 && c.get("c").value() == 3 && c.get("d").value() == 4);
}

static void test_erase_and_zero_capacity() {
    LruCache<int, int> c(3);
    c.put(1, 1);
    c.put(2, 2);
    assert(c.erase(1) && !c.erase(1));
    assert(!c.get(1).has_value());
    assert(c.size() == 1);
    c.put(3, 3);
    c.put(4, 4);                     // evicts 2
    assert(!c.get(2).has_value() && c.get(3).value() == 3 && c.get(4).value() == 4);
    c.clear();
    assert(c.empty() && !c.get(4).has_value());

    LruCache<int, int> z(0);
    z.put(1, 1);
    assert(z.empty() && !z.get(1).has_value());
    assert(!z.erase(1));
}

static void test_concurrent_mixed() {
    constexpr int kKeys = 256, kThreads = 4;
    LruCache<int, int> c(64);
    std::atomic<long> puts{0};
    std::vector<std::thread> ts;
    for (int t = 0; t < kThreads; ++t) {
        ts.emplace_back([&c, t, &puts] {
            for (int k = t; k < kKeys; k += kThreads) {
                c.put(k, k);
                puts.fetch_add(1, std::memory_order_relaxed);
                if (auto v = c.get(k)) assert(*v == k);
                if (k % 16 == 0) c.erase(k);
                (void)c.size();
            }
        });
    }
    for (auto& th : ts) th.join();
    assert(puts.load() == kKeys);
    assert(c.size() == c.capacity());  // cache stayed bounded
}

static void test_concurrent_all_retained() {
    constexpr int kKeys = 300, kThreads = 4;
    LruCache<int, int> c(kKeys);  // capacity >= keys, so nothing is evicted
    std::vector<std::thread> ts;
    for (int t = 0; t < kThreads; ++t) {
        ts.emplace_back([&c, t] {
            for (int k = t; k < kKeys; k += kThreads) {
                c.put(k, k * 7);
                assert(c.get(k).value() == k * 7);
            }
        });
    }
    for (auto& th : ts) th.join();
    assert(c.size() == static_cast<std::size_t>(kKeys));
    for (int k = 0; k < kKeys; ++k) assert(c.get(k).value() == k * 7);
}

int main() {
    test_eviction_order();
    test_update_existing_key();
    test_erase_and_zero_capacity();
    test_concurrent_mixed();
    test_concurrent_all_retained();
    return 0;
}
