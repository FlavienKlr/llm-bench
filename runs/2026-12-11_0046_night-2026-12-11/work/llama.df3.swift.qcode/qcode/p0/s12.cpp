#include <cassert>
#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <iostream>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        items_.splice(items_.begin(), items_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing key
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        // Evict if at capacity
        if (items_.size() >= capacity_) {
            auto& back = items_.back();
            map_.erase(back.first);
            items_.pop_back();
        }
        items_.emplace_front(key, value);
        map_[key] = items_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() {
        std::lock_guard<std::mutex> lock(mtx_);
        return items_.size();
    }

private:
    std::size_t capacity_;
    std::mutex mtx_;
    std::list<std::pair<K, V>> items_; // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

// Helper to build LRU order string for testing eviction
std::string orderOf(LRUCache<int, int>& cache, const std::vector<int>& keys) {
    std::string result;
    for (auto k : keys) {
        auto v = cache.get(k);
        result += (v.has_value() ? std::to_string(k) + "," : "X,");
    }
    return result;
}

int main() {
    // --- Test 1: Basic put/get ---
    {
        LRUCache<int, std::string> c(3);
        c.put(1, "one");
        c.put(2, "two");
        c.put(3, "three");
        assert(c.get(1).value() == "one");
        assert(c.get(2).value() == "two");
        assert(c.get(3).value() == "three");
        assert(!c.get(99).has_value());
    }

    // --- Test 2: Eviction order ---
    // capacity 3: insert 1,2,3 -> access 1 -> insert 4 evicts LRU (2)
    {
        LRUCache<int, int> c(3);
        c.put(1, 10); c.put(2, 20); c.put(3, 30);
        c.get(1);            // 1 becomes MRU, order: 1,3,2
        c.put(4, 40);        // evicts 2 (LRU)
        assert(c.get(1).value() == 10);
        assert(c.get(3).value() == 30);
        assert(c.get(4).value() == 40);
        assert(!c.get(2).has_value()); // 2 was evicted
    }

    // --- Test 3: Update existing key moves to MRU ---
    {
        LRUCache<int, int> c(3);
        c.put(1, 1); c.put(2, 2); c.put(3, 3);
        c.put(1, 100);       // update 1 -> MRU, LRU is 2
        c.put(4, 4);         // evicts 2
        assert(c.get(1).value() == 100);
        assert(!c.get(2).has_value());
        assert(c.get(3).value() == 3);
        assert(c.get(4).value() == 4);
    }

    // --- Test 4: Erase ---
    {
        LRUCache<int, int> c(3);
        c.put(1, 1); c.put(2, 2); c.put(3, 3);
        assert(c.erase(2) == true);
        assert(!c.get(2).has_value());
        assert(c.get(1).value() == 1);
        assert(c.get(3).value() == 3);
        assert(c.erase(99) == false);
        assert(c.size() == 2);
        c.put(4, 4);         // no eviction needed, size becomes 3
        assert(c.get(1).value() == 1);
        assert(c.get(4).value() == 4);
        c.put(5, 5);         // evicts LRU among 1,3,4
        assert(c.size() == 3);
    }

    // --- Test 5: Concurrent access from 4 threads ---
    {
        LRUCache<int, int> c(100);
        std::thread threads[4];
        for (int t = 0; t < 4; ++t) {
            threads[t] = std::thread([&c, t]() {
                for (int i = 0; i < 1000; ++i) {
                    int key = t * 1000 + i;
                    c.put(key, key * 2);
                    auto val = c.get(key);
                    if (val.has_value()) {
                        assert(val.value() == key * 2);
                    }
                    c.erase(key);
                }
            });
        }
        for (auto& th : threads) th.join();
    }

    std::cout << "All tests passed.\n";
    return 0;
}
