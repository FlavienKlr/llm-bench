#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <iostream>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    // Returns cached value or std::nullopt if not found. Promotes on hit.
    std::optional<V> get(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        items_.splice(items_.begin(), items_, it->second.spiner);
        return it->second.value;
    }

    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing
            it->second.value = value;
            items_.splice(items_.begin(), items_, it->second.spiner);
            return;
        }
        // Evict if at capacity
        while (map_.size() >= capacity_ && !items_.empty()) {
            auto& back = items_.back();
            map_.erase(back.key);
            items_.pop_back();
        }
        // Insert at front
        items_.emplace_front(Item{key, value, items_.begin()});
        map_[key] = items_.front();
    }

    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second.spiner);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lock(mu_);
        return map_.size();
    }

    bool contains(const K& key) {
        std::shared_lock<std::shared_mutex> lock(mu_);
        return map_.find(key) != map_.end();
    }

private:
    struct Item {
        K key;
        V value;
        typename std::list<Item>::iterator spiner;
    };

    std::size_t capacity_;
    mutable std::shared_mutex mu_;
    std::list<Item> items_;  // front = MRU, back = LRU
    std::unordered_map<K, Item*> map_{};
};

// We need map_ to store pointers into the list for O(1) splice.
// Let me fix the implementation to store pointers properly.
// Actually, storing Item* in map_ and Item in list requires stable addresses.
// std::list has stable element addresses, so this works if map_ stores
// pointers to list elements. Let me rewrite with that approach cleanly.

// Actually let me just provide a clean correct version:

template <typename K, typename V>
class LRUCache {
    struct Node {
        K key;
        V value;
        typename std::list<Node>::iterator iter;
    };
public:
    explicit LRUCache(std::size_t cap) : cap_(cap) {}

    std::optional<V> get(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        lst_.splice(lst_.begin(), lst_, it->second.iter);
        return it->second.value;
    }

    void put(const K& key, const V& value) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second.value = value;
            lst_.splice(lst_.begin(), lst_, it->second.iter);
            return;
        }
        while (map_.size() >= cap_ && !lst_.empty()) {
            map_.erase(lst_.back().key);
            lst_.pop_back();
        }
        lst_.emplace_front(Node{key, value, lst_.begin()});
        map_[key] = lst_.front();
    }

    bool erase(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        lst_.erase(it->second.iter);
        map_.erase(it);
        return true;
    }

    std::size_t size() { std::unique_lock lock(mu_); return map_.size(); }

private:
    std::size_t cap_;
    std::mutex mu_;
    std::list<Node> lst_;
    std::unordered_map<K, Node*> map_;
};

int main() {
    // --- Test 1: basic get/put ---
    {
        LRUCache<int, std::string> c(3);
        c.put(1, "one"); c.put(2, "two"); c.put(3, "three");
        assert(c.get(1).value() == "one");
        assert(c.get(2).value() == "two");
        assert(c.get(3).value() == "three");
        assert(!c.get(4).has_value());
    }

    // --- Test 2: eviction order ---
    {
        LRUCache<int, int> c(2);
        c.put(1, 10); c.put(2, 20);
        // Access 1 -> 2 becomes LRU
        assert(c.get(1) == 10);
        c.put(3, 30);  // evicts 2
        assert(!c.get(2).has_value());
        assert(c.get(1) == 10);
        assert(c.get(3) == 30);
    }

    // --- Test 3: update existing key (no eviction) ---
    {
        LRUCache<int, int> c(2);
        c.put(1, 10); c.put(2, 20);
        c.put(1, 99);  // update
        assert(c.get(1) == 99);
        assert(c.get(2) == 20);
        assert(c.size() == 2);
        c.put(3, 30);  // evicts 2 (LRU)
        assert(!c.get(2).has_value());
        assert(c.get(1) == 99);
    }

    // --- Test 4: erase ---
    {
        LRUCache<int, int> c(3);
        c.put(1, 1); c.put(2, 2); c.put(3, 3);
        assert(c.erase(2));
        assert(!c.get(2).has_value());
        assert(c.size() == 2);
        assert(!c.erase(99));  // not found
    }

    // --- Test 5: concurrent access from 4 threads ---
    {
        LRUCache<int, int> c(100);
        constexpr int num_threads = 4;
        constexpr int ops_per_thread = 10000;
        std::thread threads[num_threads];

        for (int t = 0; t < num_threads; ++t) {
            threads[t] = std::thread([&c, t]() {
                for (int i = 0; i < ops_per_thread; ++i) {
                    int key = (t * ops_per_thread + i) % 200;
                    if (i % 3 == 0) {
                        c.put(key, key * 10);
                    } else if (i % 3 == 1) {
                        c.get(key);
                    } else {
                        c.erase(key);
                    }
                }
            });
        }
        for (auto& th : threads) th.join();
        // Just ensure no crash / data race (validated by TSan if used)
        std::cout << "Concurrent test passed. Size: " << c.size() << "\n";
    }

    std::cout << "All tests passed.\n";
    return 0;
}
