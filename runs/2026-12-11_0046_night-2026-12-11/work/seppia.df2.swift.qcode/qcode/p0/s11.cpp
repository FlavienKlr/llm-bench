#include <cassert>
#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <thread>
#include <iostream>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : cap_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lk(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        list_.splice(list_.begin(), list_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& val) {
        std::lock_guard<std::mutex> lk(mtx_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = val;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        if (list_.size() >= cap_) {
            auto& back = list_.back();
            map_.erase(back.first);
            list_.pop_back();
        }
        list_.emplace_front(key, val);
        map_[key] = list_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lk(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lk(mtx_);
        return list_.size();
    }

private:
    std::size_t cap_;
    std::mutex mtx_;
    std::list<std::pair<K, V>> list_; // front = MRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Test 1: basic put/get
    {
        LRUCache<int, int> c(3);
        c.put(1, 10);
        c.put(2, 20);
        c.put(3, 30);
        assert(c.get(1).value() == 10);
        assert(c.get(2).value() == 20);
        assert(c.get(3).value() == 30);
        assert(!c.get(99).has_value());
    }

    // Test 2: eviction order (LRU evicted)
    {
        LRUCache<int, int> c(3);
        c.put(1, 10);
        c.put(2, 20);
        c.put(3, 30);
        c.get(1);        // 1 is now MRU, order: 1,3,2
        c.put(4, 40);    // evicts 2 (LRU)
        assert(!c.get(2).has_value());
        assert(c.get(1).value() == 10);
        assert(c.get(3).value() == 30);
        assert(c.get(4).value() == 40);
    }

    // Test 3: update existing key
    {
        LRUCache<int, int> c(2);
        c.put(1, 10);
        c.put(2, 20);
        c.put(1, 100);   // update
        assert(c.get(1).value() == 100);
        assert(c.size() == 2);
        c.put(3, 30);    // should evict 2 (LRU after 1 was updated)
        assert(!c.get(2).has_value());
    }

    // Test 4: erase
    {
        LRUCache<int, int> c(3);
        c.put(1, 10);
        c.put(2, 20);
        assert(c.erase(1) == true);
        assert(c.erase(1) == false);
        assert(!c.get(1).has_value());
        assert(c.get(2).value() == 20);
        assert(c.size() == 1);
    }

    // Test 5: concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        constexpr int num_threads = 4;
        constexpr int ops_per_thread = 500;

        std::vector<std::thread> threads;
        threads.reserve(num_threads);
        for (int t = 0; t < num_threads; ++t) {
            threads.emplace_back([&cache, t]() {
                for (int i = 0; i < ops_per_thread; ++i) {
                    int key = (t * ops_per_thread + i) % 100;
                    cache.put(key, key * 10);
                    cache.get(key);
                    if (i % 5 == 0) cache.erase(key);
                }
            });
        }
        for (auto& th : threads) th.join();
        // No assertion on content (non-deterministic), just no crash/deadlock
        std::cout << "Concurrent test passed (no deadlock/crash).\n";
    }

    std::cout << "All tests passed.\n";
    return 0;
}
