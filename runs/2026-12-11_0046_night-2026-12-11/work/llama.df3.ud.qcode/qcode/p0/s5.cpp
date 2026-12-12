#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <thread>
#include <unordered_map>
#include <iostream>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    // Returns cached value or nullopt if not present. Promotes on hit.
    std::optional<V> get(const K& key) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        order_.erase(it->second.orderIt);
        order_.push_front({key, it->second.value});
        it->second.orderIt = std::next(order_.begin());
        // Fix: we need to update the iterator stored for the new front
        // Actually, let's restructure to avoid this issue
        return it->second.value;
    }

    void put(const K& key, const V& value) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing
            it->second.value = value;
            order_.erase(it->second.orderIt);
            order_.push_front({key, value});
            it->second.orderIt = std::next(order_.begin());
            // Re-store the correct iterator
            map_[key].orderIt = order_.begin();
            return;
        }
        if (order_.size() >= capacity_) {
            // Evict LRU (back)
            auto& back = order_.back();
            map_.erase(back.key);
            order_.pop_back();
        }
        order_.push_front({key, value});
        map_[key] = Entry{value, std::next(order_.begin())};
        // Fix: the entry at front should point to begin()
        map_[key].orderIt = order_.begin();
    }

    bool erase(const K& key) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second.orderIt);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock lock(mutex_);
        return map_.size();
    }

private:
    struct Entry {
        V value;
        std::list<std::pair<K, V>>::iterator orderIt;
    };

    mutable std::shared_mutex mutex_;
    std::size_t capacity_;
    std::list<std::pair<K, V>> order_; // front = MRU, back = LRU
    std::unordered_map<K, Entry> map_;
};

// Redesign with cleaner iterator management
template <typename K, typename V>
class LRUCache2 {
public:
    explicit LRUCache2(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second.it, std::next(it->second.it));
        return it->second.value;
    }

    void put(const K& key, const V& value) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second.value = value;
            order_.splice(order_.begin(), order_, it->second.it, std::next(it->second.it));
            return;
        }
        if (map_.size() >= capacity_) {
            auto& lru = order_.back();
            map_.erase(lru.first);
            order_.pop_back();
        }
        order_.emplace_front(key, value);
        map_[key] = Entry{value, order_.begin()};
    }

    bool erase(const K& key) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second.it);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock lock(mutex_);
        return map_.size();
    }

private:
    struct Entry {
        V value;
        std::list<std::pair<K, V>>::iterator it;
    };

    mutable std::shared_mutex mutex_;
    std::size_t capacity_;
    std::list<std::pair<K, V>> order_; // front = MRU, back = LRU
    std::unordered_map<K, Entry> map_;
};

int main() {
    // Test 1: Basic put/get
    {
        LRUCache2<int, int> c(3);
        c.put(1, 100);
        c.put(2, 200);
        c.put(3, 300);
        assert(c.get(1).value() == 100);
        assert(c.get(2).value() == 200);
        assert(c.get(3).value() == 300);
        assert(c.get(4) == std::nullopt);
    }

    // Test 2: Eviction order
    {
        LRUCache2<int, int> c(2);
        c.put(1, 10);
        c.put(2, 20);
        c.get(1);       // 1 is now MRU, 2 is LRU
        c.put(3, 30);   // evicts 2 (LRU)
        assert(c.get(1).value() == 10);
        assert(c.get(2) == std::nullopt);
        assert(c.get(3).value() == 30);
    }

    // Test 3: Update existing key
    {
        LRUCache2<int, int> c(2);
        c.put(1, 10);
        c.put(2, 20);
        c.put(1, 99);   // update
        assert(c.get(1).value() == 99);
        assert(c.size() == 2);
    }

    // Test 4: Erase
    {
        LRUCache2<int, int> c(3);
        c.put(1, 10);
        c.put(2, 20);
        assert(c.erase(1) == true);
        assert(c.get(1) == std::nullopt);
        assert(c.erase(1) == false);
        assert(c.size() == 1);
    }

    // Test 5: Concurrent access from 4 threads
    {
        LRUCache2<int, int> c(50);
        std::vector<std::thread> threads;
        for (int t = 0; t < 4; ++t) {
            threads.emplace_back([&c, t]() {
                for (int i = 0; i < 1000; ++i) {
                    int key = t * 1000 + i;
                    c.put(key % 100, key);
                    c.get(key % 50);
                    if (i % 10 == 0) c.erase(key % 30);
                }
            });
        }
        for (auto& th : threads) th.join();
        assert(c.size() <= 50);
    }

    std::cout << "All tests passed.\n";
    return 0;
}
