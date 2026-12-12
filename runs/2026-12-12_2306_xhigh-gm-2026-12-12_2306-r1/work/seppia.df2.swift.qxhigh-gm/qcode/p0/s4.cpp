// Thread-safe LRU cache in C++17.  Build: g++ -std=c++17 -pthread lru.cpp
#include <cassert>
#include <cstddef>
#include <iostream>
#include <iterator>
#include <list>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {
        assert(capacity_ > 0 && "capacity must be positive");
    }
    LRUCache(const LRUCache&) = delete;
    LRUCache& operator=(const LRUCache&) = delete;

    // Returns the value if present; also marks the key most-recently-used.
    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lk(m_);
        auto it = m_.find(key);
        if (it == m_.end()) return std::nullopt;
        touch(it->second);
        return it->second->second;
    }

    bool contains(const K& key) const {
        std::lock_guard<std::mutex> lk(m_);
        return m_.find(key) != m_.end();
    }

    // Inserts or updates; returns false when the insert evicted an entry.
    bool put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lk(m_);
        auto it = m_.find(key);
        if (it != m_.end()) {                 // update in place, refresh recency
            it->second->second = value;
            touch(it->second);
            return true;
        }
        list_.emplace_front(key, value);
        m_[key] = list_.begin();
        if (m_.size() > capacity_) {          // evict least-recently-used
            auto victim = std::prev(list_.end());
            m_.erase(victim->first);
            list_.erase(victim);
            return false;
        }
        return true;
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lk(m_);
        auto it = m_.find(key);
        if (it == m_.end()) return false;
        list_.erase(it->second);
        m_.erase(it);
        return true;
    }

    std::size_t size() const { std::lock_guard<std::mutex> lk(m_); return m_.size(); }
    std::size_t capacity() const { return capacity_; }

private:
    using List = std::list<std::pair<K, V>>;   // front() == most recently used
    void touch(typename List::iterator it) {   // caller holds m_
        if (it != list_.begin()) list_.splice(list_.begin(), list_, it);
    }
    List list_;
    std::unordered_map<K, typename List::iterator> m_;
    std::size_t capacity_;
    mutable std::mutex m_;
};

static void testEvictionOrder() {
    LRUCache<std::string, int> c(3);
    assert(c.capacity() == 3 && c.size() == 0);
    assert(c.put("a", 1) && c.put("b", 2) && c.put("c", 3));
    assert(c.size() == 3 && !c.contains("zz"));
    assert(c.get("a") == 1);                  // 'a' -> MRU, so 'b' is LRU
    assert(!c.put("d", 4));                   // eviction occurred
    assert(!c.contains("b") && c.contains("a") && c.contains("c") && c.contains("d"));
    assert(!c.put("e", 5));                   // 'c' is now LRU
    assert(!c.contains("c") && c.contains("a") && c.contains("d") && c.contains("e"));
    assert(c.size() == 3 && c.get("b") == std::nullopt);
    std::cout << "eviction order ok\n";
}

static void testUpdateExistingKey() {
    LRUCache<int, int> c(2);
    assert(c.put(1, 10) && c.put(2, 20));     // order: [2, 1]
    assert(c.put(1, 11));                     // update: no growth, 1 -> MRU
    assert(c.size() == 2 && c.get(1) == 11);  // order: [1, 2]
    assert(!c.put(3, 30));                    // evicts LRU entry 2
    assert(!c.contains(2) && c.contains(1) && c.contains(3));
    LRUCache<int, int> one(1);
    assert(one.put(7, 70) && one.put(7, 71));
    assert(one.size() == 1 && one.get(7) == 71);
    assert(!one.put(8, 80) && !one.contains(7) && one.contains(8));
    std::cout << "updates ok\n";
}

static void testErase() {
    LRUCache<int, int> c(3);
    assert(c.put(1, 1) && c.put(2, 2) && c.put(3, 3));
    assert(!c.erase(99));                     // missing key
    assert(c.erase(2) && !c.contains(2) && c.size() == 2);
    assert(c.put(4, 4));                      // back to capacity: no eviction
    assert(c.size() == 3 && c.contains(4) && c.contains(1) && c.contains(3));
    assert(c.erase(3) && c.erase(1) && c.size() == 1);
    assert(c.get(4) == 4 && !c.get(3));
    std::cout << "erase ok\n";
}

static void testConcurrent() {
    constexpr std::size_t kCap = 64, kIters = 20000;
    constexpr int kKeys = 300;
    LRUCache<int, int> c(kCap);
    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t) {
        threads.emplace_back([&c, t] {
            for (int i = 0; i < kIters; ++i) {
                int key = (t * 7 + i) % kKeys;         // keys overlap between threads
                c.put(key, key * 1000 + t);
                c.get(key);
                if (i % 13 == 0) c.erase((key + 1) % kKeys);
                assert(c.size() <= kCap);              // invariant under contention
            }
        });
    }
    for (auto& th : threads) th.join();
    assert(c.size() <= kCap);
    for (int key = 0; key < kKeys; ++key) {            // key part of value is stable
        if (auto v = c.get(key)) assert(*v / 1000 == key);
    }
    assert(c.size() <= kCap);
    std::cout << "concurrent access ok\n";
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrent();
    std::cout << "all LRU cache tests passed\n";
    return 0;
}
