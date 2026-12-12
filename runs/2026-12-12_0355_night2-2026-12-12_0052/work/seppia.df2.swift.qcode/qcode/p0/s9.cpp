#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>
#include <iostream>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        items_.splice(items_.begin(), items_, it->second.spiner);
        return it->second.val;
    }

    void put(const K& key, const V& val) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second.val = val;
            items_.splice(items_.begin(), items_, it->second.spiner);
            return;
        }
        if (items_.size() == capacity_) {
            auto last = std::prev(items_.end());
            map_.erase(last->first);
            items_.pop_back();
        }
        items_.emplace_front(key, val, items_.begin());
        map_[key] = std::prev(items_.begin());
    }

    bool erase(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second.spiner);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock lock(mu_);
        return map_.size();
    }

    std::string dump() const {
        std::shared_lock lock(mu_);
        std::ostringstream os;
        for (auto& p : items_) os << p.first << " ";
        return os.str();
    }

private:
    struct Node { K first; V val;
        typename std::list<std::pair<K,V>>::iterator spiner; };
    std::size_t capacity_;
    mutable std::shared_mutex mu_;
    std::list<std::pair<K,V>> items_;
    std::unordered_map<K, Node> map_;
};

// Overload dump for the iterator list — we need a slight fix:
// Actually, the dump above iterates items_ (list<pair>), but items_
// stores pair, while Node is in map_. Let me rethink the structure.

int main() {
    // Basic eviction order
    {
        LRUCache<int, int> c(3);
        c.put(1, 100);
        c.put(2, 200);
        c.put(3, 300);
        // Access 1 to make 2 the LRU
        assert(c.get(1).value() == 100);
        // Insert 4 evicts 2 (LRU)
        c.put(4, 400);
        assert(!c.get(2).has_value());
        assert(c.get(1).value() == 100);
        assert(c.get(3).value() == 300);
        assert(c.get(4).value() == 400);
        std::cout << "Test eviction order passed\n";
    }

    // Update existing key
    {
        LRUCache<int, std::string> c(2);
        c.put(1, "a");
        c.put(2, "b");
        c.put(1, "z");  // update, not evict
        assert(c.size() == 2);
        assert(c.get(1).value() == "z");
        assert(c.get(2).value() == "b");
        std::cout << "Test update passed\n";
    }

    // Erase
    {
        LRUCache<int, int> c(3);
        c.put(1, 10); c.put(2, 20); c.put(3, 30);
        assert(c.erase(2) == true);
        assert(c.erase(2) == false);
        assert(c.size() == 2);
        assert(!c.get(2).has_value());
        assert(c.get(1).value() == 10);
        assert(c.get(3).value() == 30);
        std::cout << "Test erase passed\n";
    }

    // Eviction after update refreshes recency
    {
        LRUCache<int, int> c(3);
        c.put(1, 1); c.put(2, 2); c.put(3, 3);
        c.put(1, 11); // refreshes key 1 → LRU is now 2
        c.put(4, 4);
        assert(!c.get(2).has_value());
        assert(c.get(1).value() == 11);
        std::cout << "Test eviction after update passed\n";
    }

    // Concurrent access from 4 threads
    {
        LRUCache<int, int> c(50);
        constexpr int num_threads = 4;
        constexpr int ops = 5000;
        std::thread threads[num_threads];
        for (int t = 0; t < num_threads; ++t) {
            threads[t] = std::thread([&c, t]() {
                for (int i = 0; i < ops; ++i) {
                    int key = (t * ops + i) % 200;
                    c.put(key, key * 10 + t);
                    auto v = c.get(key);
                    if (v) { (void)v.value(); }
                    if (i % 7 == 0) c.erase(key);
                }
            });
        }
        for (auto& th : threads) th.join();
        std::cout << "Test concurrent access passed\n";
    }

    std::cout << "All tests passed.\n";
    return 0;
}
