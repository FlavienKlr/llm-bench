#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Thread-safe LRU cache: std::list holds entries (front = most recently used),
// std::unordered_map maps key -> list iterator. std::shared_mutex guards both.
template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    // Returns a copy of the value for key if present (refreshing recency),
    // otherwise std::nullopt.
    std::optional<V> get(const K& key) {
        std::unique_lock<std::shared_mutex> lk(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        list_.splice(list_.begin(), list_, it->second);
        return it->second->second;
    }

    // Inserts or updates key; evicts the least recently used entry if full.
    void put(const K& key, const V& value) {
        if (capacity_ == 0) return;
        std::unique_lock<std::shared_mutex> lk(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {                 // update existing key
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        if (list_.size() == capacity_) {        // evict LRU (back)
            map_.erase(list_.back().first);
            list_.pop_back();
        }
        list_.emplace_front(key, value);
        map_[key] = list_.begin();
    }

    // Removes key if present; returns true iff erased.
    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lk(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lk(mu_);
        return map_.size();
    }

    std::size_t capacity() const { return capacity_; }

private:
    using List = std::list<std::pair<K, V>>;
    std::size_t capacity_;
    mutable std::shared_mutex mu_;
    List list_;
    std::unordered_map<K, typename List::iterator> map_;
};

static void testEvictionOrder() {
    LRUCache<int, int> c(3);
    c.put(1, 10); c.put(2, 20); c.put(3, 30);
    assert(c.get(1) == 10);          // 1 becomes most recent; 2 is now LRU
    c.put(4, 40);                    // evicts 2
    assert(!c.get(2) && c.size() == 3);
    assert(c.get(1) == 10 && c.get(3) == 30 && c.get(4) == 40);
    c.put(5, 50);                    // LRU is now 3 -> evicted
    assert(!c.get(3) && c.get(1) == 10 && c.get(4) == 40 && c.get(5) == 50);
}

static void testUpdateAndErase() {
    LRUCache<int, int> c(2);
    c.put(1, 1); c.put(2, 2);
    c.put(1, 11);                    // update existing key, size unchanged
    assert(c.size() == 2 && c.get(1) == 11);
    c.put(3, 3);                     // evicts 2
    assert(!c.get(2) && c.get(1) == 11 && c.get(3) == 3 && c.size() == 2);
    assert(c.erase(3));              // existing key erased
    assert(!c.erase(3) && !c.erase(99));
    assert(c.size() == 1 && !c.get(3) && c.get(1) == 11);
    LRUCache<int, int> zero(0);      // zero capacity is a no-op
    zero.put(1, 1);
    assert(zero.size() == 0 && !zero.get(1));
}

static void testConcurrent() {
    constexpr int kThreads = 4, kOps = 5000;
    LRUCache<int, int> c(64);
    for (int i = 0; i < 100; ++i) c.put(i, i);
    std::vector<std::thread> ts;
    for (int t = 0; t < kThreads; ++t) {
        ts.emplace_back([&c, t] {
            for (int i = 0; i < kOps; ++i) {
                int key = (t * 31 + i) % 200;
                c.put(key, key * 2);
                c.get(key);
                if (i % 7 == 0) c.erase(key + 1);
            }
        });
    }
    for (auto& th : ts) th.join();
    assert(c.size() > 0 && c.size() <= 64);
    int probe = 12345;
    c.put(probe, probe * 2);         // cache still functional after concurrency
    assert(c.get(probe) == probe * 2);
}

int main() {
    testEvictionOrder();
    testUpdateAndErase();
    testConcurrent();
    return 0;
}
