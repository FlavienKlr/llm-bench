#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <cassert>
#include <thread>
#include <string>
#include <iostream>

template<typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        order_.splice(order_.begin(), order_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (order_.size() >= capacity_) {
            auto last = order_.back();
            map_.erase(last.first);
            order_.pop_back();
        }
        order_.push_front({key, value});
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

private:
    using ListEntry = std::pair<K, V>;
    std::size_t capacity_;
    mutable std::mutex mu_;
    std::list<ListEntry> order_; // front = most recent
    std::unordered_map<K, typename std::list<ListEntry>::iterator> map_;
};

// Helper to check keys present via get
template<typename K, typename V>
void expect_keys(LRUCache<K,V>& cache, std::initializer_list<K> keys) {
    for (auto& k : keys) {
        assert(cache.get(k).has_value() && "key should exist");
    }
}

int main() {
    // --- Test 1: Basic put/get ---
    {
        LRUCache<int, std::string> c(3);
        c.put(1, "one");
        c.put(2, "two");
        c.put(3, "three");
        assert(c.get(1)->value() == "one");
        assert(c.get(2)->value() == "two");
        assert(c.get(3)->value() == "three");
        assert(!c.get(4).has_value());
    }

    // --- Test 2: Eviction order ---
    {
        LRUCache<int, int> c(3);
        c.put(1, 10);
        c.put(2, 20);
        c.put(3, 30);
        // Access 1 to make it recently used
        c.get(1);
        // Insert 4, should evict 2 (LRU)
        c.put(4, 40);
        assert(!c.get(2).has_value() && "2 should be evicted");
        assert(c.get(1)->value() == 10);
        assert(c.get(3)->value() == 30);
        assert(c.get(4)->value() == 40);
    }

    // --- Test 3: Update existing key (no eviction, promotes to MRU) ---
    {
        LRUCache<int, int> c(2);
        c.put(1, 100);
        c.put(2, 200);
        c.put(1, 111); // update, promotes 1
        assert(c.get(1)->value() == 111);
        // Now insert 3, should evict 2
        c.put(3, 300);
        assert(!c.get(2).has_value());
        assert(c.get(1)->value() == 111);
        assert(c.get(3)->value() == 300);
    }

    // --- Test 4: Erase ---
    {
        LRUCache<int, int> c(3);
        c.put(1, 10);
        c.put(2, 20);
        c.put(3, 30);
        assert(c.erase(2) == true);
        assert(!c.get(2).has_value());
        assert(c.erase(2) == false);
        assert(c.size() == 2);
        assert(c.get(1)->value() == 10);
        assert(c.get(3)->value() == 30);
    }

    // --- Test 5: Concurrent access from 4 threads ---
    {
        LRUCache<int, int> c(50);
        // Pre-populate
        for (int i = 0; i < 50; ++i) c.put(i, i * 10);

        std::thread t1([&]() {
            for (int i = 0; i < 1000; ++i) {
                c.put(i % 60, i);
                c.get(i % 60);
            }
        });
        std::thread t2([&]() {
            for (int i = 0; i < 1000; ++i) {
                c.put((i + 10) % 60, i);
                c.get((i + 5) % 60);
            }
        });
        std::thread t3([&]() {
            for (int i = 0; i < 1000; ++i) {
                c.erase(i % 30);
                c.put(i % 60, i * 2);
            }
        });
        std::thread t4([&]() {
            for (int i = 0; i < 1000; ++i) {
                c.get(i % 60);
                c.put(i % 55, i * 3);
            }
        });
        t1.join(); t2.join(); t3.join(); t4.join();
        // After concurrent ops, cache should not exceed capacity
        assert(c.size() <= c.capacity());
    }

    // --- Test 6: Capacity 1 ---
    {
        LRUCache<int, int> c(1);
        c.put(1, 10);
        assert(c.get(1)->value() == 10);
        c.put(2, 20);
        assert(!c.get(1).has_value());
        assert(c.get(2)->value() == 20);
    }

    std::cout << "All LRU cache tests passed.\n";
    return 0;
}
