#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>

// Thread-safe LRU cache. order_ front = most recently used, back = LRU.
template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {
        if (capacity == 0) throw std::invalid_argument("capacity must be > 0");
    }

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second); // mark as used
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) { // update existing key and refresh recency
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (order_.size() == capacity_) { // evict least recently used
            map_.erase(order_.back().first);
            order_.pop_back();
        }
        order_.emplace_front(key, value);
        map_.emplace(key, order_.begin());
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lk(mu_);
        return map_.size();
    }

private:
    using List = std::list<std::pair<K, V>>;
    std::size_t capacity_;
    mutable std::mutex mu_;
    List order_;
    std::unordered_map<K, List::iterator> map_;
};

static void testEvictionOrder() {
    LRUCache<int, int> c(3);
    c.put(1, 100); c.put(2, 200); c.put(3, 300);
    assert(c.get(1).value() == 100); // refresh 1, so 2 is now LRU
    c.put(4, 400);                   // evicts 2
    assert(!c.get(2).has_value());
    assert(c.get(3).value() == 300);
    assert(c.get(4).value() == 400);
    assert(c.size() == 3);
}

static void testUpdate() {
    LRUCache<std::string, int> c(2);
    c.put("a", 1); c.put("b", 2);
    c.put("a", 11); // update in place, no growth, refreshes recency
    assert(c.size() == 2);
    assert(c.get("a").value() == 11);
    c.put("c", 3);  // "b" is LRU and gets evicted
    assert(!c.get("b").has_value());
    assert(c.get("a").value() == 11);
    assert(c.get("c").value() == 3);
}

static void testErase() {
    LRUCache<int, int> c(3);
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    assert(c.erase(2));
    assert(!c.erase(2));
    assert(!c.get(2).has_value());
    assert(c.size() == 2);
    c.put(4, 4);
    assert(c.size() == 3);
    assert(c.get(1).value() == 1);
    assert(c.get(4).value() == 4);
}

static void testConcurrent() {
    LRUCache<int, int> cache(50);
    auto worker = [&cache](int id) {
        for (int i = 0; i < 2000; ++i) {
            cache.put(i % 100, i + id);
            cache.get((i + 1) % 100);
            if (i % 7 == 0) cache.erase(i % 60);
        }
    };
    std::thread t1(worker, 0), t2(worker, 1), t3(worker, 2), t4(worker, 3);
    t1.join(); t2.join(); t3.join(); t4.join();
    assert(cache.size() <= 50);
}

int main() {
    testEvictionOrder();
    testUpdate();
    testErase();
    testConcurrent();
    return 0;
}
