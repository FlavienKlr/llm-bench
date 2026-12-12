#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        order_.splice(order_.begin(), order_, it->second.spent_it);
        return it->second.value;
    }

    void put(const K& key, const V& value) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing key
            it->second.value = value;
            order_.splice(order_.begin(), order_, it->second.spent_it);
            return;
        }
        // Evict if at capacity
        if (map_.size() >= capacity_ && capacity_ > 0) {
            auto& back = order_.back();
            map_.erase(back.key);
            order_.pop_back();
        }
        if (capacity_ == 0) return;
        order_.push_front({key, value, order_.begin()});
        map_[key] = {key, value, order_.begin()};
    }

    bool erase(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second.spent_it);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock lock(mu_);
        return map_.size();
    }

    std::size_t capacity() const { return capacity_; }

private:
    struct Node {
        K key;
        V value;
        typename std::list<Node>::iterator spent_it;
    };

    std::size_t capacity_;
    mutable std::shared_mutex mu_;
    std::list<Node> order_;  // front = MRU, back = LRU
    std::unordered_map<K, Node> map_;
};

// --------------- Helpers for unit tests ---------------

std::string to_string(const std::vector<int>& v) {
    std::ostringstream oss;
    oss << "[";
    for (std::size_t i = 0; i < v.size(); ++i) {
        if (i) oss << ",";
        oss << v[i];
    }
    oss << "]";
    return oss.str();
}

// --------------- Unit Tests ---------------

void test_basic_put_get() {
    LRUCache<int, std::string> cache(3);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");

    auto v1 = cache.get(1);
    assert(v1.has_value() && v1.value() == "one");
    auto v2 = cache.get(2);
    assert(v2.has_value() && v2.value() == "two");
    auto v3 = cache.get(3);
    assert(v3.has_value() && v3.value() == "three");

    // Non-existent key
    auto v4 = cache.get(4);
    assert(!v4.has_value());

    assert(cache.size() == 3);
}

void test_eviction_order() {
    LRUCache<int, int> cache(3);
    cache.put(1, 100);
    cache.put(2, 200);
    cache.put(3, 300);

    // Access 1 to make it MRU, so 2 becomes LRU
    cache.get(1);

    // Insert 4 => should evict 2 (LRU)
    cache.put(4, 400);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).has_value());
    assert(cache.get(3).has_value());
    assert(cache.get(4).has_value());
    assert(cache.size() == 3);
}

void test_update_existing_key() {
    LRUCache<int, int> cache(2);
    cache.put(1, 10);
    cache.put(2, 20);

    // Update key 1
    cache.put(1, 99);
    assert(cache.size() == 2);
    auto v = cache.get(1);
    assert(v.has_value() && v.value() == 99);

    // Key 1 is now MRU, key 2 is LRU
    // Adding 3 should evict 2
    cache.put(3, 30);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).has_value());
    assert(cache.get(3).has_value());
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);

    assert(cache.erase(2));
    assert(!cache.get(2).has_value());
    assert(cache.size() == 2);

    // Erase non-existent
    assert(!cache.erase(99));

    // After erasing 2, adding 4 should not evict anything yet (size 2 < 3)
    cache.put(4, 40);
    assert(cache.size() == 3);
    assert(cache.get(1).has_value());
    assert(cache.get(3).has_value());
    assert(cache.get(4).has_value());
}

void test_eviction_with_updates() {
    LRUCache<int, int> cache(3);
    cache.put(1, 1);
    cache.put(2, 2);
    cache.put(3, 3);

    // Update 1 => 1 becomes MRU: order is [1, 3, 2]
    cache.put(1, 10);
    // Add 4 => evicts 2 (LRU)
    cache.put(4, 4);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).has_value() && cache.get(1).value() == 10);
    assert(cache.get(3).has_value());
    assert(cache.get(4).has_value());
}

void test_concurrent_access() {
    LRUCache<int, int> cache(50);
    constexpr int num_threads = 4;
    constexpr int iterations = 1000;

    std::vector<std::thread> threads;
    threads.reserve(num_threads);

    for (int t = 0; t < num_threads; ++t) {
        threads.emplace_back([&cache, t]() {
            for (int i = 0; i < iterations; ++i) {
                int key = t * 100 + (i % 30);  // keys in range [t*100, t*100+29]
                cache.put(key, i);
                cache.get(key);
                if (i % 5 == 0) {
                    cache.erase(key);
                }
            }
        });
    }

    for (auto& th : threads) {
        th.join();
    }

    // Just verify no crash and size is within bounds
    assert(cache.size() <= cache.capacity());
}

void test_capacity_one() {
    LRUCache<int, int> cache(1);
    cache.put(1, 10);
    assert(cache.get(1).has_value());
    cache.put(2, 20);
    assert(!cache.get(1).has_value());
    assert(cache.get(2).has_value() && cache.get(2).value() == 20);
    assert(cache.size() == 1);
}

int main() {
    test_basic_put_get();
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_eviction_with_updates();
    test_concurrent_access();
    test_capacity_one();
    return 0;
}
