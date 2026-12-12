#include <cassert>
#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>
#include <iostream>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    // Returns cached value or std::nullopt if not found. Promotes on hit.
    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        items_.splice(items_.begin(), items_, it->second);
        return it->second->second;
    }

    // Insert or update. Evicts LRU item if over capacity.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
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

    // Returns true if key was removed.
    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return items_.size();
    }

    bool contains(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.find(key) != map_.end();
    }

private:
    std::size_t capacity_;
    std::mutex mutex_;
    std::list<std::pair<K, V>> items_; // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

// ---------- Tests ----------

void test_basic_get_put() {
    LRUCache<int, std::string> cache(3);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");

    assert(cache.get(1).value() == "one");
    assert(cache.get(2).value() == "two");
    assert(cache.get(3).value() == "three");
    assert(!cache.get(4).has_value());
    std::cout << "  test_basic_get_put PASSED\n";
}

void test_eviction_order() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);

    // Access key 1 to make key 2 the LRU
    assert(cache.get(1).value() == 10);

    // Insert 4 -> should evict 2
    cache.put(4, 40);
    assert(!cache.contains(2));
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
    std::cout << "  test_eviction_order PASSED\n";
}

void test_update_existing_key() {
    LRUCache<int, std::string> cache(2);
    cache.put(1, "a");
    cache.put(2, "b");

    // Update existing key
    cache.put(1, "updated");
    assert(cache.get(1).value() == "updated");
    assert(cache.size() == 2);

    // After update, 1 is MRU, so 2 is LRU
    cache.put(3, "c");
    assert(!cache.contains(2));
    assert(cache.get(1).value() == "updated");
    std::cout << "  test_update_existing_key PASSED\n";
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 1);
    cache.put(2, 2);
    cache.put(3, 3);

    assert(cache.erase(2) == true);
    assert(!cache.contains(2));
    assert(cache.size() == 2);
    assert(cache.erase(2) == false); // already removed
    std::cout << "  test_erase PASSED\n";
}

void test_eviction_on_full_capacity() {
    LRUCache<int, int> cache(2);
    cache.put(1, 100);
    cache.put(2, 200);
    cache.put(3, 300); // evicts 1

    assert(!cache.contains(1));
    assert(cache.get(2).value() == 200);
    assert(cache.get(3).value() == 300);
    std::cout << "  test_eviction_on_full_capacity PASSED\n";
}

void test_concurrent_access() {
    LRUCache<int, int> cache(50);
    constexpr int kNumItems = 200;
    constexpr int kNumThreads = 4;

    std::vector<std::thread> threads;
    threads.reserve(kNumThreads);

    for (int t = 0; t < kNumThreads; ++t) {
        threads.emplace_back([&cache, t]() {
            for (int i = 0; i < kNumItems; ++i) {
                int key = (t * kNumItems + i) % 500;
                cache.put(key, key * 10);

                auto val = cache.get(key);
                // Key should exist right after put (unless evicted by another thread,
                // which is acceptable in concurrent scenario)

                if ((i % 5) == 0) {
                    cache.erase(key);
                }
            }
        });
    }

    for (auto& t : threads) {
        t.join();
    }

    // After concurrent ops, cache size should not exceed capacity
    assert(cache.size() <= 50);
    std::cout << "  test_concurrent_access PASSED\n";
}

int main() {
    std::cout << "Running LRU Cache tests:\n";
    test_basic_get_put();
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_eviction_on_full_capacity();
    test_concurrent_access();
    std::cout << "All tests passed!\n";
    return 0;
}
