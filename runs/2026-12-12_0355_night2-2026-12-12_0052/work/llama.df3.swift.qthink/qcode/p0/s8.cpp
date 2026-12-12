#include <cassert>
#include <cstddef>
#include <iostream>
#include <list>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Thread-safe LRU cache: front of items_ == most recently used.
template <typename K, typename V>
class LruCache {
public:
    explicit LruCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return std::nullopt;
        items_.splice(items_.begin(), items_, it->second);  // mark as most recent
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        if (capacity_ == 0) return;
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it != index_.end()) {
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        if (index_.size() >= capacity_) {
            index_.erase(items_.back().first);
            items_.pop_back();
        }
        items_.emplace_front(key, value);
        index_.emplace(key, items_.begin());
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        items_.erase(it->second);
        index_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return index_.size();
    }

    std::vector<K> order() const {  // diagnostics / tests: LRU-first order
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<K> out;
        out.reserve(items_.size());
        for (const auto& kv : items_) out.push_back(kv.first);
        return out;
    }

private:
    std::size_t capacity_;
    mutable std::mutex mutex_;
    std::list<std::pair<K, V>> items_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> index_;
};

static void testEvictionOrder() {
    LruCache<int, std::string> c(2);
    c.put(1, "one");
    c.put(2, "two");
    assert(c.size() == 2);
    assert((c.get(1).value() == "one"));      // 1 becomes most recently used
    c.put(3, "three");                        // evicts LRU key 2
    assert(!c.get(2).has_value());
    assert((c.get(3).value() == "three"));
    assert(c.size() == 2);
    assert((c.order() == std::vector<int>{3, 1}));
    c.put(4, "four");                         // evicts LRU key 1
    assert(!c.get(1).has_value());
    assert((c.order() == std::vector<int>{4, 3}));
    LruCache<int, int> c1(1);
    c1.put(7, 70);
    c1.put(8, 80);
    assert(c1.size() == 1 && !c1.get(7).has_value() && c1.get(8).value() == 80);
    LruCache<int, int> c0(0);
    c0.put(1, 1);
    assert(c0.size() == 0 && !c0.get(1).has_value());
}

static void testUpdateExistingKey() {
    LruCache<int, int> c(2);
    c.put(1, 10);
    c.put(2, 20);
    c.put(1, 11);  // update: no eviction, refreshes recency
    assert(c.size() == 2);
    assert(c.get(1).value() == 11);
    assert((c.order() == std::vector<int>{1, 2}));
    c.put(3, 30);  // key 2 is now LRU
    assert(!c.get(2).has_value() && c.get(1).value() == 11);
}

static void testErase() {
    LruCache<std::string, int> c(3);
    c.put("a", 1);
    c.put("b", 2);
    c.put("c", 3);
    assert(c.erase("b") && !c.erase("b"));
    assert(c.size() == 2 && !c.get("b").has_value());
    assert((c.order() == std::vector<std::string>{"c", "a"}));
    c.put("b", 20);  // erased key can be re-inserted
    assert(c.get("b").value() == 20 && c.size() == 3);
    assert(c.erase("c") && c.erase("a") && c.erase("b") && c.size() == 0);
}

static void testConcurrent() {
    const std::size_t kCap = 64;
    LruCache<int, int> c(kCap);
    std::vector<std::thread> threads;
    threads.reserve(4);
    for (int t = 0; t < 4; ++t) {
        threads.emplace_back([&c, t] {
            for (int i = 0; i < 5000; ++i) {
                const int key = t * 100000 + i % 500;
                c.put(key, key + t);
                if (i % 3 == 0) (void)c.get(key);
                if (i % 5 == 0) (void)c.erase(key);
            }
        });
    }
    for (auto& th : threads) th.join();
    assert(c.size() <= kCap);
    for (int t = 0; t < 4; ++t) {  // deterministic post-run checks
        c.put(1000 + t, t);
        assert(c.get(1000 + t).value() == t);
    }
    assert(c.size() <= kCap && c.size() >= 1);
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrent();
    std::cout << "all tests passed\n";
    return 0;
}
