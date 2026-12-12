#include <cassert>
#include <atomic>
#include <list>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Thread-safe LRU cache: front == most recently used, back == least recently used.
template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second);
        return it->second->second;
    }

    // Returns false only when capacity is zero.
    bool put(K key, V value) {
        if (capacity_ == 0) return false;
        std::lock_guard<std::mutex> lk(mu_);
        auto it = index_.find(key);
        if (it != index_.end()) {
            it->second->second = std::move(value);
            order_.splice(order_.begin(), order_, it->second);
            return true;
        }
        order_.emplace_front(std::move(key), std::move(value));
        index_.emplace(order_.front().first, order_.begin());
        if (index_.size() > capacity_) {
            auto lru = std::prev(order_.end());
            index_.erase(lru->first);
            order_.erase(lru);
        }
        return true;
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

private:
    using List = std::list<std::pair<K, V>>;
    mutable std::mutex mu_;
    std::size_t capacity_;
    List order_;
    std::unordered_map<K, typename List::iterator> index_;
};

static void testBasic() {
    LRUCache<int, int> c(2);
    assert(c.size() == 0);
    assert(!c.get(1).has_value());
    assert(c.put(1, 10));
    assert(c.get(1) == 10);
    assert(c.put(2, 20));
    assert(c.get(2) == 20);
    assert(c.size() == 2);
}

static void testEvictionOrder() {
    LRUCache<int, int> c(3);
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    assert(c.get(1) == 1);          // makes 2 the LRU entry
    c.put(4, 4);                    // evicts 2
    assert(!c.get(2).has_value());
    assert(c.get(1) == 1 && c.get(3) == 3 && c.get(4) == 4);
    assert(c.size() == 3);
    c.put(5, 5);                    // evicts 3
    assert(!c.get(3).has_value());
    assert(c.get(1) == 1 && c.get(4) == 4 && c.get(5) == 5);
    LRUCache<std::string, int> s(2);
    s.put("a", 1); s.put("b", 2); s.put("c", 3);
    assert(!s.get("a").has_value() && s.get("b") == 2 && s.get("c") == 3);
}

static void testUpdate() {
    LRUCache<int, int> c(2);
    c.put(1, 1); c.put(2, 2);
    assert(c.put(1, 100));          // update: no growth
    assert(c.size() == 2 && c.get(1) == 100 && c.get(2) == 2);
    c.put(3, 3);                    // 2 is now LRU
    assert(!c.get(2).has_value() && c.get(1) == 100 && c.get(3) == 3);
}

static void testErase() {
    LRUCache<int, int> c(3);
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    assert(c.erase(2) && !c.get(2).has_value() && c.size() == 2);
    assert(!c.erase(2));
    assert(c.put(2, 22) && c.get(2) == 22 && c.size() == 3);
    assert(c.erase(1) && c.size() == 2);
    c.put(9, 9);                    // evicts 3, the LRU entry
    assert(!c.get(3).has_value() && c.get(2) == 22 && c.get(9) == 9);
    LRUCache<int, int> zero(0);
    assert(!zero.put(1, 1) && zero.size() == 0);
}

static void testConcurrent() {
    constexpr std::size_t cap = 50;
    LRUCache<int, int> c(cap);
    std::atomic<long> hits{0}, misses{0};
    auto worker = [&](int id) {
        for (int i = 0; i < 500; ++i) {
            const int key = id * 1000 + i;
            c.put(key, i);
            if (c.get(key).has_value()) ++hits; else ++misses;
            (void)c.get(id * 1000 + (i % 7));
            if (i % 10 == 0) c.erase(key);
        }
    };
    std::vector<std::thread> ts;
    for (int t = 0; t < 4; ++t) ts.emplace_back(worker, t);
    for (auto& th : ts) th.join();
    assert(c.size() <= cap);
    assert(hits.load() > 0 && misses.load() > 0);
    for (int t = 0; t < 4; ++t) {
        assert(c.put(t, t));
        assert(c.get(t) == t);
    }
    assert(c.size() <= cap);
}

int main() {
    testBasic();
    testEvictionOrder();
    testUpdate();
    testErase();
    testConcurrent();
    return 0;
}
