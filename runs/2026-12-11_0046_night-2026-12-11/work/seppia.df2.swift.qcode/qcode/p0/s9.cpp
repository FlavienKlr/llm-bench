#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <string>
#include <cassert>
#include <thread>
#include <iostream>
#include <vector>
#include <atomic>

template<typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        items_.splice(items_.begin(), items_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing key
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        // Evict if at capacity
        if (items_.size() >= capacity_) {
            auto last = std::prev(items_.end());
            map_.erase(last->first);
            items_.pop_back();
        }
        // Insert new item at front
        items_.emplace_front(key, value);
        map_[key] = items_.begin();
    }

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

private:
    std::size_t capacity_;
    std::mutex mutex_;
    std::list<std::pair<K, V>> items_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

// ─── Unit Tests ───────────────────────────────────────────────────────────────

void test_eviction_order() {
    LRUCache<int, std::string> cache(3);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");
    // Evict key 1 (LRU)
    cache.put(4, "four");
    assert(!cache.get(1).has_value());
    assert(cache.get(2).value() == "two");
    assert(cache.get(3).value() == "three");
    assert(cache.get(4).value() == "four");
    std::cout << "  test_eviction_order PASSED\n";
}

void test_update_existing_key() {
    LRUCache<std::string, int> cache(2);
    cache.put("a", 1);
    cache.put("b", 2);
    cache.put("a", 10); // update
    assert(cache.get("a").value() == 10);
    assert(cache.get("b").value() == 2);
    // After update, "a" is MRU, so "b" is evicted next
    cache.put("c", 3);
    assert(!cache.get("b").has_value());
    assert(cache.get("a").value() == 10);
    std::cout << "  test_update_existing_key PASSED\n";
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 100);
    cache.put(2, 200);
    assert(cache.erase(1) == true);
    assert(!cache.get(1).has_value());
    assert(cache.erase(1) == false);
    assert(cache.size() == 1);
    assert(cache.get(2).value() == 200);
    std::cout << "  test_erase PASSED\n";
}

void test_concurrent_access() {
    LRUCache<int, int> cache(50);
    std::atomic<int> errors{0};
    const int num_threads = 4;
    const int ops_per_thread = 5000;

    std::vector<std::thread> threads;
    for (int t = 0; t < num_threads; ++t) {
        threads.emplace_back([&cache, &errors, t]() {
            for (int i = 0; i < ops_per_thread; ++i) {
                int key = (t * ops_per_thread + i) % 100;
                if (i % 3 == 0) {
                    cache.put(key, key * 2);
                } else if (i % 3 == 1) {
                    auto val = cache.get(key);
                    if (val.has_value() && val.value() != key * 2) {
                        errors.fetch_add(1);
                    }
                } else {
                    cache.erase(key);
                }
            }
        });
    }
    for (auto& th : threads) th.join();
    assert(errors.load() == 0);
    std::cout << "  test_concurrent_access PASSED\n";
}

int main() {
    std::cout << "Running LRU Cache tests:\n";
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_concurrent_access();
    std::cout << "All tests passed.\n";
    return 0;
}
