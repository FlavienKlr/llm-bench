#include <cassert>
#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <thread>
#include <iostream>
#include <string>
#include <sstream>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    // Returns cached value or nullopt if not present.
    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        items_.splice(items_.begin(), items_, it->second);
        return it->second->second;
    }

    // Insert or update key. Evicts LRU if capacity exceeded.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        if (items_.size() == capacity_) {
            evict();
        }
        items_.emplace_front(key, value);
        map_[key] = items_.begin();
    }

    // Erase key. Returns true if key existed.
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
        return map_.size();
    }

    std::size_t capacity() const { return capacity_; }

private:
    void evict() {
        auto& lru = items_.back();
        map_.erase(lru.first);
        items_.pop_back();
    }

    using ListEntry = std::pair<K, V>;
    std::size_t capacity_;
    std::list<ListEntry> items_;                        // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<ListEntry>::iterator> map_;
    mutable std::mutex mutex_;
};

// ─── Unit Tests ──────────────────────────────────────────────────────────────

void test_basic_get_put() {
    LRUCache<int, std::string> cache(3);
    assert(cache.get(1) == std::nullopt);
    cache.put(1, "one");
    assert(cache.get(1).value() == "one");
    assert(cache.size() == 1);
}

void test_eviction_order() {
    LRUCache<int, int> cache(3);
    cache.put(1, 100);
    cache.put(2, 200);
    cache.put(3, 300);
    // Cache: [3, 2, 1] (MRU→LRU)
    assert(cache.get(1) != std::nullopt);  // access 1 → [1, 3, 2]
    cache.put(4, 400);                      // evicts LRU (2) → [4, 1, 3]
    assert(cache.get(2) == std::nullopt);
    assert(cache.get(1).value() == 100);
    assert(cache.get(3).value() == 300);
    assert(cache.get(4).value() == 400);
}

void test_update_existing_key() {
    LRUCache<std::string, int> cache(2);
    cache.put("a", 1);
    cache.put("b", 2);
    cache.put("a", 10);   // update, "a" becomes MRU
    cache.put("c", 3);    // evicts "b"
    assert(cache.get("a").value() == 10);
    assert(cache.get("b") == std::nullopt);
    assert(cache.get("c").value() == 3);
    assert(cache.size() == 2);
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.erase(2) == true);
    assert(cache.get(2) == std::nullopt);
    assert(cache.erase(99) == false);
    assert(cache.size() == 2);
    // After erase, remaining order: 3 (MRU), 1 (LRU)
    cache.put(4, 40);    // evicts 1
    assert(cache.get(1) == std::nullopt);
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
}

void test_concurrent_access() {
    constexpr int kNumThreads = 4;
    constexpr int kOpsPerThread = 1000;
    LRUCache<int, int> cache(50);

    std::vector<std::thread> threads;
    threads.reserve(kNumThreads);
    for (int t = 0; t < kNumThreads; ++t) {
        threads.emplace_back([&cache, t]() {
            for (int i = 0; i < kOpsPerThread; ++i) {
                int key = (t * kOpsPerThread + i) % 200;
                if (i % 3 == 0) {
                    cache.put(key, key * 10);
                } else if (i % 3 == 1) {
                    cache.get(key);
                } else {
                    cache.erase(key);
                }
            }
        });
    }
    for (auto& th : threads) th.join();

    // Sanity: size must not exceed capacity
    assert(cache.size() <= cache.capacity());
    std::cout << "All tests passed.\n";
}

int main() {
    test_basic_get_put();
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_concurrent_access();
    return 0;
}
