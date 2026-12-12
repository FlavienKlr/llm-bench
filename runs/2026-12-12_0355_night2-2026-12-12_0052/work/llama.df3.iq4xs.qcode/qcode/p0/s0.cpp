#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <cassert>
#include <thread>
#include <string>
#include <vector>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t cap) : capacity_(cap) {}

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
            // Update existing key, move to front
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        // Evict if at capacity
        if (order_.size() >= capacity_ && capacity_ > 0) {
            auto& back = order_.back();
            map_.erase(back.first);
            order_.pop_back();
        }
        // Insert new entry at front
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

private:
    std::size_t capacity_;
    std::mutex mutable mu_;
    std::list<std::pair<K, V>> order_; // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

// ---------- Unit Tests ----------

void test_basic_get_put() {
    LRUCache<int, std::string> cache(2);
    cache.put(1, "one");
    cache.put(2, "two");

    assert(cache.get(1).value() == "one");
    assert(cache.get(2).value() == "two");
    assert(!cache.get(3).has_value());
    assert(cache.size() == 2);
}

void test_eviction_order() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);

    // Access key 1 to make it MRU; key 2 becomes LRU
    assert(cache.get(1).value() == 10);

    // Insert 4 → evicts LRU which is key 2
    cache.put(4, 40);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
    assert(cache.size() == 3);
}

void test_update_existing_key() {
    LRUCache<int, int> cache(2);
    cache.put(1, 10);
    cache.put(2, 20);

    // Update key 1 — should NOT evict, should promote
    cache.put(1, 99);
    assert(cache.size() == 2);
    assert(cache.get(1).value() == 99);

    // Now key 2 is LRU
    cache.put(3, 30);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 99);
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);

    assert(cache.erase(2) == true);
    assert(!cache.get(2).has_value());
    assert(cache.size() == 2);

    // Erase non-existent key
    assert(cache.erase(99) == false);

    // Erase all remaining
    assert(cache.erase(1) == true);
    assert(cache.erase(3) == true);
    assert(cache.size() == 0);
}

void test_eviction_after_erase() {
    LRUCache<int, int> cache(2);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.erase(1);

    // Key 2 is now the only entry, insert fills capacity then evicts 2
    cache.put(3, 30);
    assert(cache.size() == 2);
    assert(cache.get(2).value() == 20);
    cache.put(4, 40);
    assert(!cache.get(2).has_value());
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
}

void test_concurrent_access() {
    LRUCache<int, int> cache(50);
    constexpr int num_threads = 4;
    constexpr int ops_per_thread = 5000;

    std::vector<std::thread> threads;
    threads.reserve(num_threads);

    for (int t = 0; t < num_threads; ++t) {
        threads.emplace_back([&cache, t]() {
            for (int i = 0; i < ops_per_thread; ++i) {
                int key = (t * ops_per_thread + i) % 100;
                // Mix operations
                switch (i % 3) {
                    case 0:
                        cache.put(key, key * 10);
                        break;
                    case 1:
                        cache.get(key);
                        break;
                    case 2:
                        cache.erase(key);
                        break;
                }
            }
        });
    }

    for (auto& th : threads) th.join();

    // If we reach here without data race / crash, concurrency test passes
    assert(cache.size() <= 50);
}

int main() {
    test_basic_get_put();
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_eviction_after_erase();
    test_concurrent_access();
    return 0;
}
