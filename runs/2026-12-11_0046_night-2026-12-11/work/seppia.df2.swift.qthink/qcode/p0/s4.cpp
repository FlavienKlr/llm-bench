#include <cassert>
#include <cstddef>
#include <functional>
#include <iostream>
#include <list>
#include <mutex>
#include <optional>
#include <random>
#include <shared_mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Thread-safe LRU cache. Front of the list is most-recently-used, back is LRU.
template <typename K, typename V>
class LruCache {
public:
    explicit LruCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        if (capacity_ == 0) return std::nullopt;
        std::unique_lock<std::shared_mutex> lock(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second);  // mark MRU
        return it->second->second;
    }

    // Inserts or updates. Returns false only if an eviction happened on insert.
    bool put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mu_);
        if (capacity_ == 0) return false;
        if (auto it = index_.find(key); it != index_.end()) {
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return true;
        }
        if (order_.size() >= capacity_) {
            index_.erase(order_.back().first);
            order_.pop_back();
        }
        order_.emplace_front(key, value);
        index_[key] = order_.begin();
        return order_.size() <= capacity_;
    }

    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        order_.erase(it->second);
        index_.erase(it);
        return true;
    }

    bool contains(const K& key) { return get(key).has_value(); }
    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lock(mu_);
        return index_.size();
    }
    std::size_t capacity() const { return capacity_; }
    bool empty() const { return size() == 0; }

private:
    mutable std::shared_mutex mu_;
    std::size_t capacity_;
    std::list<std::pair<K, V>> order_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> index_;
};

static void testEvictionOrder() {
    LruCache<int, int> c(3);
    c.put(1, 10); c.put(2, 20); c.put(3, 30);
    assert(c.size() == 3);
    assert(c.get(1).value() == 10);        // 1 becomes MRU -> order 1,3,2
    assert(!c.put(4, 40));                 // evicts LRU (2)
    assert(!c.contains(2) && c.contains(1) && c.contains(3) && c.contains(4));
    assert(c.size() == 3);
    assert(c.get(3).value() == 30);        // order 3,4,1
    c.put(5, 50);                          // evicts LRU (1)
    assert(!c.contains(1) && c.contains(3) && c.contains(4) && c.contains(5));
    // Non-evicting update keeps capacity and refreshes recency.
    assert(c.put(3, 33) && c.contains(3) && c.get(3).value() == 33);
    assert(c.size() == 3);
}

static void testUpdateAndErase() {
    LruCache<std::string, std::string> c(2);
    assert(!c.empty() == (c.size() == 0));
    c.put("a", "one");
    assert(c.put("a", "two"));             // update, not an eviction
    assert(c.size() == 1 && c.get("a").value() == "two");
    c.put("b", "bee");
    assert(!c.erase("zzz") && c.size() == 2);
    assert(c.erase("a") && !c.contains("a") && c.size() == 1);
    assert(!c.erase("a"));
    c.put("c", "sea");                     // order c,b -> next insert evicts b
    c.put("d", "dee");
    assert(c.contains("c") && c.contains("d") && !c.contains("b"));
}

static void testZeroCapacity() {
    LruCache<int, int> c(0);
    assert(!c.put(1, 1) && !c.get(1).has_value() && c.size() == 0);
    assert(!c.erase(1));
}

static void testConcurrent() {
    constexpr std::size_t kCapacity = 16, kKeys = 40, kIters = 5000;
    LruCache<unsigned, unsigned> cache(kCapacity);
    std::vector<std::thread> threads;
    threads.reserve(4);
    for (std::size_t t = 0; t < 4; ++t) {
        threads.emplace_back([&cache, t]() {
            std::mt19937 rng(0xC0FFEEu + t);
            for (std::size_t i = 0; i < kIters; ++i) {
                const unsigned key = rng() % kKeys;
                switch (rng() % 3) {
                    case 0: cache.put(key, i); break;
                    case 1: (void)cache.get(key); break;
                    default: (void)cache.erase(key); break;
                }
            }
            assert(cache.size() <= kCapacity);
        });
    }
    for (auto& th : threads) th.join();
    assert(cache.size() <= kCapacity);
    assert(!cache.empty());
    std::cout << "all tests passed (cache size " << cache.size() << ")\n";
}

int main() {
    testEvictionOrder();
    testUpdateAndErase();
    testZeroCapacity();
    testConcurrent();
    return 0;
}
