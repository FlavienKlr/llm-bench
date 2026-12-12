#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <cassert>
#include <thread>
#include <string>
#include <random>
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
        if (items_.size() >= capacity_) {
            // Evict least recently used (back of list)
            auto last = items_.back();
            map_.erase(last.first);
            items_.pop_back();
        }
        items_.push_front({key, value});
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

    bool contains(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.find(key) != map_.end();
    }

private:
    using ListEntry = std::pair<K, V>;
    std::size_t capacity_;
    std::mutex mutable mutex_;
    std::list<ListEntry> items_; // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<ListEntry>::iterator> map_;
};

// ─── Unit Tests ───────────────────────────────────────────────────────────────

void test_basic_get_put() {
    LRUCache<int, std::string> cache(3);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");

    auto v = cache.get(1);
    assert(v.has_value() && v.value() == "one");
    v = cache.get(2);
    assert(v.has_value() && v.value() == "two");
    v = cache.get(3);
    assert(v.has_value() && v.value() == "three");
    v = cache.get(4);
    assert(!v.has_value());
}

void test_eviction_order() {
    LRUCache<int, int> cache(3);
    cache.put(1, 100);
    cache.put(2, 200);
    cache.put(3, 300);

    // Access key 1 to make it MRU; now LRU is key 2
    cache.get(1);

    // Insert 4 → should evict key 2 (LRU)
    cache.put(4, 400);

    assert(!cache.contains(2));
    assert(cache.contains(1));
    assert(cache.contains(3));
    assert(cache.contains(4));
    assert(cache.size() == 3);
}

void test_eviction_on_capacity() {
    LRUCache<int, int> cache(2);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30); // evicts 1 (LRU)

    assert(!cache.contains(1));
    assert(cache.contains(2));
    assert(cache.contains(3));
}

void test_update_existing_key() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);

    // Update key 1 — should become MRU
    cache.put(1, 99);

    auto v = cache.get(1);
    assert(v.has_value() && v.value() == 99);

    // Insert 4 → evicts LRU which is now key 2 (since 1 was refreshed)
    cache.put(4, 40);
    assert(!cache.contains(2));
    assert(cache.contains(1));
    assert(cache.contains(3));
    assert(cache.contains(4));
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);

    assert(cache.erase(2) == true);
    assert(!cache.contains(2));
    assert(cache.size() == 2);

    // Erase non-existent key
    assert(cache.erase(99) == false);

    // After erase, capacity is still 3, so new insert shouldn't evict
    cache.put(4, 40);
    assert(cache.size() == 3);
    assert(cache.contains(1));
    assert(cache.contains(3));
    assert(cache.contains(4));
}

void test_concurrent_access() {
    LRUCache<int, int> cache(50);
    constexpr int kNumThreads = 4;
    constexpr int kOpsPerThread = 2000;

    // Pre-populate
    for (int i = 0; i < 50; ++i) {
        cache.put(i, i * 10);
    }

    std::atomic<int> errors{0};

    auto worker = [&](int id) {
        std::mt19937 rng(id);
        std::uniform_int_distribution<int> keyDist(0, 80);
        std::uniform_int_distribution<int> opDist(0, 2);

        for (int i = 0; i < kOpsPerThread; ++i) {
            int key = keyDist(rng);
            int op = opDist(rng);
            if (op == 0) {
                cache.put(key, key * 100 + i);
            } else if (op == 1) {
                cache.get(key);
            } else {
                cache.erase(key);
            }
        }
    };

    std::thread threads[kNumThreads];
    for (int t = 0; t < kNumThreads; ++t) {
        threads[t] = std::thread(worker, t);
    }
    for (int t = 0; t < kNumThreads; ++t) {
        threads[t].join();
    }

    // After concurrent ops, cache should not exceed capacity
    assert(cache.size() <= 50);
    assert(errors == 0);
}

int main() {
    test_basic_get_put();
    test_eviction_order();
    test_eviction_on_capacity();
    test_update_existing_key();
    test_erase();
    test_concurrent_access();
    return 0;
}
