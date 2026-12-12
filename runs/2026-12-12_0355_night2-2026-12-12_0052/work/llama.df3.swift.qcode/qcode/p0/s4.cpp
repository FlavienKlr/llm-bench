#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <cassert>
#include <string>
#include <thread>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    // Returns cached value or nullopt if not present. Promotes key to most-recent.
    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        order_.splice(order_.begin(), order_, it->second);
        return it->second->second;
    }

    // Inserts or updates key. Evicts LRU item if over capacity.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing key, move to front
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (order_.size() >= capacity_) {
            // Evict last (least recently used)
            map_.erase(order_.back().first);
            order_.pop_back();
        }
        order_.emplace_front(key, value);
        map_[key] = order_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mu_);
        return map_.size();
    }

    std::size_t capacity() const { return capacity_; }

    // Peek at key order without modifying (for testing only)
    std::list<K> keysLRUToMRU() const {
        std::lock_guard<std::mutex> lock(mu_);
        std::list<K> result;
        for (auto it = order_.rbegin(); it != order_.rend(); ++it)
            result.push_back(it->first);
        return result;
    }

private:
    std::size_t capacity_;
    std::mutex mu_;
    std::list<std::pair<K, V>> order_; // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Test 1: Basic get/put
    {
        LRUCache<int, std::string> c(3);
        c.put(1, "one");
        c.put(2, "two");
        c.put(3, "three");
        assert(c.get(1).value() == "one");
        assert(c.get(2).value() == "two");
        assert(c.get(3).value() == "three");
        assert(!c.get(4).has_value());
    }

    // Test 2: Eviction order
    {
        LRUCache<int, int> c(3);
        c.put(1, 10);
        c.put(2, 20);
        c.put(3, 30);
        c.get(1);        // 1 becomes MRU, order: 2(LRU), 3, 1(MRU)
        c.put(4, 40);    // evict 2, order: 3(LRU), 1, 4(MRU)
        assert(!c.get(2).has_value());
        assert(c.get(3).has_value());
        assert(c.get(1).has_value());
        assert(c.get(4).has_value());
    }

    // Test 3: Update existing key
    {
        LRUCache<int, int> c(2);
        c.put(1, 10);
        c.put(2, 20);
        c.put(1, 100);   // update key 1, promotes to MRU
        assert(c.get(1).value() == 100);
        assert(c.get(2).has_value());
        assert(c.size() == 2);
    }

    // Test 4: Erase
    {
        LRUCache<int, int> c(3);
        c.put(1, 10);
        c.put(2, 20);
        c.put(3, 30);
        assert(c.erase(2));
        assert(!c.get(2).has_value());
        assert(c.size() == 2);
        assert(!c.erase(99));
    }

    // Test 5: Capacity eviction edge case (capacity=1)
    {
        LRUCache<int, int> c(1);
        c.put(1, 1);
        c.put(2, 2); // evicts 1
        assert(!c.get(1).has_value());
        assert(c.get(2).value() == 2);
    }

    // Test 6: Concurrent access from 4 threads
    {
        LRUCache<int, int> c(50);
        std::thread threads[4];
        for (int t = 0; t < 4; ++t) {
            threads[t] = std::thread([&c, t]() {
                for (int i = 0; i < 500; ++i) {
                    int key = (t * 500 + i) % 100;
                    c.put(key, i);
                    c.get(key);
                    if (i % 10 == 0) c.erase(key);
                }
            });
        }
        for (auto& th : threads) th.join();
        assert(c.size() <= c.capacity());
    }

    return 0;
}
