#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <thread>
#include <unordered_map>
#include <vector>

// Thread-safe LRU cache: std::shared_mutex for reader-writer access.
template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    // Returns cached value or nullopt; promotes key to most-recently-used.
    std::optional<V> get(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second);  // MRU front
        return it->second->second;
    }

    bool contains(const K& key) const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return map_.find(key) != map_.end();
    }

    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {                    // update existing key
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (map_.size() == capacity_) evict_lru();  // capacity eviction
        order_.push_front({key, value});
        map_[key] = order_.begin();
    }

    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return map_.size();
    }

private:
    void evict_lru() {  // caller holds unique lock
        assert(!order_.empty());
        map_.erase(order_.back().first);
        order_.pop_back();
    }

    std::size_t capacity_;
    mutable std::shared_mutex mutex_;
    std::list<std::pair<K, V>> order_;  // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // --- eviction order ---
    LRUCache<int, int> c(3);
    c.put(1, 10); c.put(2, 20); c.put(3, 30);
    c.get(1);                       // 1 becomes MRU; 2 is now LRU
    c.put(4, 40);                   // evicts 2
    assert(!c.contains(2));
    assert(c.contains(1) && c.contains(3) && c.contains(4));
    assert(c.get(1) == std::optional<int>(10));
    assert(c.get(4) == std::optional<int>(40));

    // --- update of existing key (no eviction, order promoted) ---
    c.put(3, 33);
    assert(c.size() == 3);
    assert(c.get(3) == std::optional<int>(33));
    c.put(5, 50);                   // LRU is now 4 -> evicted
    assert(!c.contains(4) && c.contains(3));

    // --- erase ---
    assert(c.erase(1));
    assert(!c.erase(1));
    assert(c.size() == 2 && !c.contains(1));
    assert(c.get(99) == std::nullopt);

    // --- concurrent access from 4 threads ---
    LRUCache<int, int> cc(50);
    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t) {
        threads.emplace_back([&cc, t] {
            for (int i = 0; i < 5000; ++i) {
                int key = (t * 7919 + i) % 200;
                cc.put(key, key * t + i);
                cc.get(key);
                if (i % 5 == 0) cc.erase(key);
                if (i % 100 == 0) (void)cc.size();
            }
        });
    }
    for (auto& th : threads) th.join();
    assert(cc.size() <= 50);

    return 0;
}
