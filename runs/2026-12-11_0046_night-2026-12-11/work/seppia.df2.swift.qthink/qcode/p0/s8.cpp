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

// Thread-safe LRU cache. Front of list_ == most recently used,
// back of list_ == eviction candidate.
template <typename K, typename V>
class LRUCache {
public:
    using List = std::list<std::pair<K, V>>;

    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    bool get(const K& key, V& out) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.splice(list_.begin(), list_, it->second);  // mark MRU
        out = it->second->second;
        return true;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mu_);
        if (auto it = map_.find(key); it != map_.end()) {
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        list_.emplace_front(key, value);
        map_.emplace(key, list_.begin());
        while (list_.size() > capacity_) {
            map_.erase(list_.back().first);
            list_.pop_back();
        }
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second);
        map_.erase(it);
        return true;
    }

    void clear() {
        std::lock_guard<std::mutex> lock(mu_);
        list_.clear();
        map_.clear();
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mu_);
        return map_.size();
    }

private:
    mutable std::mutex mu_;
    List list_;
    std::unordered_map<K, typename List::iterator> map_;
    std::size_t capacity_;
};

static void test_basic() {
    LRUCache<int, int> c(2);
    int v = 0;
    assert(!c.get(1, v));
    c.put(1, 10);
    assert(c.get(1, v) && v == 10);
    assert(c.size() == 1);
}

static void test_update_existing() {
    LRUCache<int, int> c(2);
    int v = 0;
    c.put(1, 1); c.put(2, 2);
    c.put(1, 111);                       // update: no growth, 1 becomes MRU
    assert(c.size() == 2);
    assert(c.get(1, v) && v == 111);
    c.put(3, 3);                         // evicts LRU (2), not 1
    assert(c.get(1, v) && v == 111);
    assert(!c.get(2, v) && c.get(3, v));
}

static void test_eviction_order() {
    LRUCache<int, std::string> c(3);
    std::string s;
    c.put(1, "one"); c.put(2, "two"); c.put(3, "three");
    assert(c.get(1, s) && s == "one");   // 1 -> MRU, 2 now LRU
    c.put(4, "four");                    // evicts 2
    assert(!c.get(2, s) && c.size() == 3);
    assert(c.get(1, s) && s == "one");
    assert(c.get(3, s) && s == "three");
    assert(c.get(4, s) && s == "four");
    c.put(5, "five");                    // evicts 3
    assert(!c.get(3, s) && c.get(4, s) && c.get(5, s));
}

static void test_erase() {
    LRUCache<int, int> c(3);
    int v = 0;
    c.put(1, 1); c.put(2, 2);
    assert(c.erase(1) && !c.erase(1));
    assert(!c.get(1, v) && c.get(2, v) && v == 2);
    assert(c.size() == 1);
    c.clear();
    assert(c.size() == 0 && !c.get(2, v));
    c.put(1, 9);                          // re-insert after erase
    assert(c.get(1, v) && v == 9);
}

static void test_edge_cases() {
    LRUCache<int, int> zero(0);
    int v = 0;
    zero.put(1, 1);
    assert(zero.size() == 0 && !zero.get(1, v));
    LRUCache<int, int> one(1);
    for (int i = 0; i < 100; ++i) {
        one.put(i, i);
        assert(one.size() == 1);
    }
    assert(!one.get(0, v) && one.get(99, v) && v == 99);
}

static void test_concurrent() {
    constexpr std::size_t kCap = 100;
    constexpr int kIters = 5000;
    LRUCache<int, int> c(kCap);
    std::vector<std::thread> ts;
    ts.reserve(4);
    for (int t = 0; t < 4; ++t) {
        ts.emplace_back([&c, t] {
            int v = 0;
            for (int i = 0; i < kIters; ++i) {
                c.put(t * 1000 + i, i);
                int probe = t * 1000 + ((i + 3) % kIters);
                (void)c.get(probe, v);
                if (i % 7 == 0) c.erase(t * 1000 + (i + 1));
            }
        });
    }
    for (auto& th : ts) th.join();
    assert(c.size() <= kCap);
    c.clear();
    for (std::size_t i = 0; i < kCap; ++i) c.put(static_cast<int>(i), static_cast<int>(i));
    assert(c.size() == kCap);
    int v = -1;
    for (std::size_t i = 0; i < kCap; ++i) assert(c.get(static_cast<int>(i), v) && v == i);
}

int main() {
    test_basic();
    test_update_existing();
    test_eviction_order();
    test_erase();
    test_edge_cases();
    test_concurrent();
    std::cout << "all tests passed\n";
}
