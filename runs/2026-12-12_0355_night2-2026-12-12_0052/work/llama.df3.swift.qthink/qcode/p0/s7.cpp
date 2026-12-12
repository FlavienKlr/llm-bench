#include <cassert>
#include <cstddef>
#include <mutex>
#include <optional>
#include <random>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>
#include <iostream>
#include <list>

// Thread-safe LRU cache: std::list holds the recency order (front = most
// recently used, back = least recently used); the unordered_map gives O(1)
// lookup and splice-based promotion.
template <typename K, typename V>
class LruCache {
  public:
    explicit LruCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second);  // promote to MRU
        return it->second->second;
    }

    bool contains(const K& key) {  // no recency side effect
        std::lock_guard<std::mutex> lock(mu_);
        return index_.find(key) != index_.end();
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mu_);
        if (auto it = index_.find(key); it != index_.end()) {  // in-place update
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (capacity_ == 0) return;  // zero capacity stores nothing
        order_.emplace_front(key, value);
        index_.emplace(key, order_.begin());
        while (order_.size() > capacity_) {  // evict LRU (back)
            index_.erase(order_.back().first);
            order_.pop_back();
        }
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
        return index_.size();
    }

  private:
    mutable std::mutex mu_;
    std::size_t capacity_;
    std::list<std::pair<K, V>> order_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> index_;
};

static void test_eviction_order() {
    LruCache<int, int> c(3);
    c.put(1, 10); c.put(2, 20); c.put(3, 30);
    assert(*c.get(1) == 10);   // 2 becomes the least recently used
    c.put(4, 40);              // evicts 2
    assert(!c.contains(2) && c.size() == 3);
    assert(*c.get(3) == 30 && *c.get(4) == 40);
    c.put(5, 50);              // evicts 1 (now LRU)
    assert(!c.contains(1) && c.contains(3) && c.contains(4) && c.contains(5));
}

static void test_update_existing_key() {
    LruCache<int, std::string> c(2);
    c.put(1, "a"); c.put(2, "b");
    c.put(1, "z");                       // update, not a new entry
    assert(c.size() == 2 && *c.get(1) == "z");
    c.put(3, "c");                       // 2 is LRU -> evicted
    assert(!c.contains(2) && c.contains(1) && c.contains(3));
    LruCache<int, int> tiny(1);          // capacity 1 keeps only the MRU
    tiny.put(7, 1); tiny.put(8, 2);
    assert(tiny.size() == 1 && !tiny.contains(7) && *tiny.get(8) == 2);
}

static void test_erase_and_zero_capacity() {
    LruCache<int, int> c(3);
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    assert(c.erase(2) && !c.erase(2) && c.size() == 2);
    c.put(4, 4);                         // evicts 1, since 2 was removed
    assert(!c.contains(1) && c.contains(3) && c.contains(4));
    LruCache<int, int> z(0);
    z.put(1, 1);
    assert(z.size() == 0 && !z.get(1).has_value() && !z.erase(1));
}

static void test_concurrent_access() {
    constexpr int kThreads = 4, kOps = 2000, kCap = 64;
    LruCache<int, int> c(kCap);
    std::atomic<long> hits{0};
    std::vector<std::thread> ts;
    for (int t = 0; t < kThreads; ++t)
        ts.emplace_back([&, t] {
            std::mt19937 rng(1234u + t);
            for (int i = 0; i < kOps; ++i) {
                const int key = static_cast<int>(rng() % 256);
                switch (rng() % 3) {
                    case 0: c.put(key, i); break;
                    case 1: if (c.get(key)) ++hits; break;
                    default: c.erase(key); break;
                }
            }
        });
    for (auto& th : ts) th.join();
    assert(hits > 0 && c.size() <= static_cast<std::size_t>(kCap));
    c.put(999, 999);                     // still usable after join
    assert(*c.get(999) == 999);
}

int main() {
    test_eviction_order();
    test_update_existing_key();
    test_erase_and_zero_capacity();
    test_concurrent_access();
    std::cout << "all tests passed\n";
    return 0;
}
