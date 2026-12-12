#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <cassert>
#include <thread>
#include <string>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t cap) : capacity_(cap) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        items_.splice(items_.begin(), items_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        if (items_.size() == capacity_) {
            auto& back = items_.back();
            map_.erase(back.first);
            items_.pop_back();
        }
        items_.emplace_front(key, value);
        map_[key] = items_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mu_);
        return map_.size();
    }

private:
    using ListIt = typename std::list<std::pair<K, V>>::iterator;
    std::size_t capacity_;
    std::list<std::pair<K, V>> items_; // front = most recently used
    std::unordered_map<K, ListIt> map_;
    mutable std::mutex mu_;
};

int main() {
    // --- Test: basic put and get ---
    {
        LRUCache<int, std::string> c(3);
        c.put(1, "one");
        c.put(2, "two");
        c.put(3, "three");
        assert(c.get(1).value() == "one");
        assert(c.get(2).value() == "two");
        assert(c.get(3).value() == "three");
    }

    // --- Test: eviction order ---
    {
        LRUCache<int, int> c(3);
        c.put(1, 10);
        c.put(2, 20);
        c.put(3, 30);
        // Access 1 to make it recently used; 2 is now LRU
        assert(c.get(1).value() == 10);
        // Insert 4 evicts key 2
        c.put(4, 40);
        assert(!c.get(2).has_value());
        assert(c.get(1).value() == 10);
        assert(c.get(3).value() == 30);
        assert(c.get(4).value() == 40);
    }

    // --- Test: update existing key ---
    {
        LRUCache<int, int> c(2);
        c.put(1, 100);
        c.put(2, 200);
        c.put(1, 999); // update, does not increase size
        assert(c.size() == 2);
        assert(c.get(1).value() == 999);
        // After update, key 1 is MRU; key 2 is LRU
        c.put(3, 300); // evicts key 2
        assert(!c.get(2).has_value());
        assert(c.get(1).value() == 999);
        assert(c.get(3).value() == 300);
    }

    // --- Test: erase ---
    {
        LRUCache<int, int> c(3);
        c.put(1, 10);
        c.put(2, 20);
        c.put(3, 30);
        assert(c.erase(2));
        assert(!c.get(2).has_value());
        assert(c.size() == 2);
        assert(!c.erase(99)); // erase non-existent
        assert(c.get(1).value() == 10);
        assert(c.get(3).value() == 30);
    }

    // --- Test: eviction on capacity 1 ---
    {
        LRUCache<int, int> c(1);
        c.put(1, 10);
        assert(c.get(1).value() == 10);
        c.put(2, 20);
        assert(!c.get(1).has_value());
        assert(c.get(2).value() == 20);
    }

    // --- Test: concurrent access from 4 threads ---
    {
        LRUCache<int, int> cache(50);
        constexpr int num_threads = 4;
        constexpr int iterations = 1000;

        std::thread threads[num_threads];
        for (int t = 0; t < num_threads; ++t) {
            threads[t] = std::thread([&cache, t]() {
                for (int i = 0; i < iterations; ++i) {
                    int key = (t * iterations + i) % 100;
                    cache.put(key, key * 10 + t);
                    auto val = cache.get(key);
                    // Value should exist since we just put it
                    (void)val;
                    if (i % 5 == 0) {
                        cache.erase(key);
                    }
                }
            });
        }
        for (auto& th : threads) th.join();
        // No crashes or data races = pass (verify under TSan for full check)
        assert(cache.size() <= 50);
    }

    return 0;
}
