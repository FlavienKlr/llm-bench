#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <cassert>
#include <thread>
#include <string>
#include <algorithm>

template<typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t cap) : capacity_(cap) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (order_.size() == capacity_) {
            auto& back = order_.back();
            map_.erase(back.first);
            order_.pop_back();
        }
        order_.push_front({key, value});
        map_[key] = order_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.size();
    }

    std::size_t capacity() const { return capacity_; }

private:
    using ListEntry = std::pair<K, V>;
    std::size_t capacity_;
    mutable std::mutex mutex_;
    std::list<ListEntry> order_; // front = most recent
    std::unordered_map<K, typename std::list<ListEntry>::iterator> map_;
};

// Helper to build a comma-separated string from a range of keys
template<typename It>
std::string join(It first, It last) {
    std::string s;
    for (; first != last; ++first) {
        if (!s.empty()) s += ',';
        s += std::to_string(*first);
    }
    return s;
}

void test_basic_get_put() {
    LRUCache<int, std::string> cache(3);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");

    assert(cache.get(1).value() == "one");
    assert(cache.get(2).value() == "two");
    assert(cache.get(3).value() == "three");
    assert(!cache.get(4).has_value());
    assert(cache.size() == 3);
}

void test_eviction_order() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);

    // Access 1 to make it recently used, then insert 4 → evicts 2
    cache.get(1);
    cache.put(4, 40);

    assert(cache.get(2) == std::nullopt);
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
    assert(cache.size() == 3);
}

void test_update_existing_key() {
    LRUCache<int, int> cache(2);
    cache.put(1, 100);
    cache.put(2, 200);

    // Update key 1 — should not evict anything, and 1 becomes MRU
    cache.put(1, 999);
    assert(cache.get(1).value() == 999);
    assert(cache.size() == 2);

    // Insert 3 → evicts 2 (least recently used)
    cache.put(3, 300);
    assert(cache.get(2) == std::nullopt);
    assert(cache.get(1).value() == 999);
    assert(cache.get(3).value() == 300);
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);

    assert(cache.erase(2) == true);
    assert(cache.get(2) == std::nullopt);
    assert(cache.size() == 2);

    // Erase non-existent key
    assert(cache.erase(99) == false);

    // After erase, eviction should work correctly on remaining keys
    cache.put(4, 40);
    cache.put(5, 50);
    // LRU order before put(5): 3(most recent after get? no—insertion order)
    // Actually: after put(1,2,3), erase(2), put(4,5): 1 is LRU, evicted by put(5)
    assert(cache.get(1) == std::nullopt);
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
    assert(cache.get(5).value() == 50);
}

void test_concurrent_access() {
    LRUCache<int, int> cache(100);
    constexpr int num_threads = 4;
    constexpr int ops_per_thread = 5000;

    // Pre-populate
    for (int i = 0; i < 50; ++i) {
        cache.put(i, i * 10);
    }

    std::vector<std::thread> threads;
    threads.reserve(num_threads);

    for (int t = 0; t < num_threads; ++t) {
        threads.emplace_back([&cache, t]() {
            for (int i = 0; i < ops_per_thread; ++i) {
                int key = (t * 100 + i) % 200;
                if (i % 3 == 0) {
                    cache.put(key, key + t);
                } else if (i % 3 == 1) {
                    cache.get(key);
                } else {
                    cache.erase(key);
                }
            }
        });
    }

    for (auto& th : threads) th.join();

    // Cache should still be valid and within capacity
    assert(cache.size() <= 100);
}

void test_capacity_one() {
    LRUCache<int, int> cache(1);
    cache.put(1, 10);
    assert(cache.get(1).value() == 10);

    cache.put(2, 20);
    assert(cache.get(1) == std::nullopt);
    assert(cache.get(2).value() == 20);
    assert(cache.size() == 1);
}

int main() {
    test_basic_get_put();
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_capacity_one();
    test_concurrent_access();
    return 0;
}
