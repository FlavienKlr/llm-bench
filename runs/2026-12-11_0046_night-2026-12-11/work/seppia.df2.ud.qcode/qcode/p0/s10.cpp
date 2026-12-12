#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <cassert>
#include <thread>
#include <string>
#include <iostream>
#include <chrono>
#include <atomic>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        order_.splice(order_.begin(), order_, it->second.sp_elem);
        return it->second.value;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing key
            it->second.value = value;
            order_.splice(order_.begin(), order_, it->second.sp_elem);
            return;
        }
        // Evict if at capacity
        if (map_.size() >= capacity_ && capacity_ > 0) {
            auto last = std::prev(order_.end());
            map_.erase(last->first);
            order_.pop_back();
        }
        // Insert new entry at front
        order_.emplace_front(key, Entry{value, {}});
        map_[key] = order_.front();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second.sp_elem);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.size();
    }

    bool contains(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.find(key) != map_.end();
    }

private:
    struct Entry {
        V value;
        std::list<std::pair<K, Entry>>::iterator sp_elem;
    };

    std::size_t capacity_;
    std::list<std::pair<K, Entry>> order_; // front = MRU, back = LRU
    std::unordered_map<K, Entry> map_;
    mutable std::mutex mutex_;
};

// --- Unit Tests ---

void test_eviction_order() {
    LRUCache<int, std::string> cache(3);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");
    // Access 1 to make it recently used
    cache.get(1);
    // Insert 4, should evict 2 (LRU)
    cache.put(4, "four");

    assert(!cache.contains(2));
    assert(cache.contains(1));
    assert(cache.contains(3));
    assert(cache.contains(4));
    std::cout << "  eviction_order: PASSED\n";
}

void test_update_existing_key() {
    LRUCache<std::string, int> cache(2);
    cache.put("a", 1);
    cache.put("b", 2);
    // Update "a" — should become most recently used
    cache.put("a", 10);
    cache.put("c", 3); // Should evict "b" (LRU)

    assert(!cache.contains("b"));
    auto val = cache.get("a");
    assert(val.has_value());
    assert(val.value() == 10);
    assert(cache.contains("c"));
    std::cout << "  update_existing_key: PASSED\n";
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);

    assert(cache.erase(2));
    assert(!cache.contains(2));
    assert(cache.size() == 2);

    assert(!cache.erase(99)); // non-existent
    cache.put(4, 40); // should not evict since we have room (size=2, cap=3)
    assert(cache.contains(1));
    assert(cache.contains(3));
    assert(cache.contains(4));
    std::cout << "  erase: PASSED\n";
}

void test_capacity_eviction_chain() {
    LRUCache<int, int> cache(2);
    cache.put(1, 1);
    cache.put(2, 2);
    cache.get(1);   // 1 is now MRU
    cache.put(3, 3); // evicts 2
    cache.get(2);   // miss
    cache.put(4, 4); // evicts 1

    assert(!cache.contains(1));
    assert(!cache.contains(2));
    assert(cache.contains(3));
    assert(cache.contains(4));
    std::cout << "  capacity_eviction_chain: PASSED\n";
}

void test_concurrent_access() {
    LRUCache<int, int> cache(50);
    constexpr int num_threads = 4;
    constexpr int ops_per_thread = 500;
    std::atomic<int> hits{0};

    auto worker = [&](int id) {
        for (int i = 0; i < ops_per_thread; ++i) {
            int key = (id * ops_per_thread + i) % 100;
            cache.put(key, i);
            auto val = cache.get(key);
            if (val.has_value()) hits.fetch_add(1, std::memory_order_relaxed);
            if (i % 7 == 0) cache.erase(key);
        }
    };

    std::thread threads[num_threads];
    for (int t = 0; t < num_threads; ++t) {
        threads[t] = std::thread(worker, t);
    }
    for (int t = 0; t < num_threads; ++t) {
        threads[t].join();
    }

    // Cache should still be in valid state
    assert(cache.size() <= 50);
    std::cout << "  concurrent_access (" << hits.load() << " hits): PASSED\n";
}

int main() {
    std::cout << "Running LRU Cache tests:\n";
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_capacity_eviction_chain();
    test_concurrent_access();
    std::cout << "All tests passed!\n";
    return 0;
}
