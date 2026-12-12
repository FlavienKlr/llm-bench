#include <cassert>
#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <iostream>
#include <thread>
#include <string>
#include <vector>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    // Returns cached value or nullopt if not present. Promotes on hit.
    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        list_.splice(list_.begin(), list_, it->second);
        return it->second->second;
    }

    // Insert or update. Evicts LRU entry if capacity exceeded.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        if (list_.size() >= capacity_) {
            auto& back = list_.back();
            map_.erase(back.first);
            list_.pop_back();
        }
        list_.push_front({key, value});
        map_[key] = list_.begin();
    }

    // Returns true if key was erased, false if not found.
    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() {
        std::lock_guard<std::mutex> lock(mutex_);
        return list_.size();
    }

private:
    std::size_t capacity_;
    std::mutex mutex_;
    std::list<std::pair<K, V>> list_; // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

// --- Helpers for checking eviction order ---
// We use a side list to track insertion/access order by observing which
// key gets evicted when we insert one beyond capacity.

void test_eviction_order() {
    LRUCache<int, int> cache(3);
    cache.put(1, 100);
    cache.put(2, 200);
    cache.put(3, 300);
    // Inserting 4 should evict 1 (LRU)
    cache.put(4, 400);
    assert(!cache.get(1).has_value());
    assert(cache.get(2).value() == 200);
    assert(cache.get(3).value() == 300);
    assert(cache.get(4).value() == 400);
}

void test_access_updates_eviction_order() {
    LRUCache<int, int> cache(3);
    cache.put(1, 100);
    cache.put(2, 200);
    cache.put(3, 300);
    // Access 1, making it MRU; LRU is now 2
    cache.get(1);
    cache.put(4, 400);
    assert(!cache.get(2).has_value()); // 2 evicted
    assert(cache.get(1).value() == 100);
    assert(cache.get(3).value() == 300);
    assert(cache.get(4).value() == 400);
}

void test_put_updates_existing_key() {
    LRUCache<int, std::string> cache(2);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(1, "ONE"); // update existing
    // 1 is now MRU, 2 is LRU
    cache.put(3, "three"); // evicts 2
    assert(cache.get(1).value() == "ONE");
    assert(!cache.get(2).has_value());
    assert(cache.get(3).value() == "three");
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.erase(2));
    assert(!cache.get(2).has_value());
    assert(!cache.erase(2)); // already gone
    assert(cache.size() == 2);
    // Eviction should now target 1 (LRU)
    cache.put(4, 40);
    assert(!cache.get(1).has_value());
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
}

void test_concurrent_access() {
    LRUCache<int, int> cache(50);
    constexpr int kNumThreads = 4;
    constexpr int kOpsPerThread = 500;

    std::vector<std::thread> threads;
    threads.reserve(kNumThreads);

    for (int t = 0; t < kNumThreads; ++t) {
        threads.emplace_back([&cache, t]() {
            for (int i = 0; i < kOpsPerThread; ++i) {
                int key = (t * kOpsPerThread + i) % 100;
                if (i % 3 == 0) {
                    cache.erase(key);
                } else if (i % 3 == 1) {
                    cache.get(key);
                } else {
                    cache.put(key, key * 10);
                }
            }
        });
    }

    for (auto& th : threads) th.join();

    // Just verify cache is in a valid state after concurrent ops
    assert(cache.size() <= 50);
}

void test_capacity_one() {
    LRUCache<int, int> cache(1);
    cache.put(1, 10);
    cache.put(2, 20);
    assert(!cache.get(1).has_value());
    assert(cache.get(2).value() == 20);
}

void test_empty_get() {
    LRUCache<std::string, double> cache(5);
    assert(!cache.get("missing").has_value());
}

int main() {
    test_eviction_order();
    std::cout << "PASS: eviction_order\n";
    test_access_updates_eviction_order();
    std::cout << "PASS: access_updates_eviction_order\n";
    test_put_updates_existing_key();
    std::cout << "PASS: put_updates_existing_key\n";
    test_erase();
    std::cout << "PASS: erase\n";
    test_capacity_one();
    std::cout << "PASS: capacity_one\n";
    test_empty_get();
    std::cout << "PASS: empty_get\n";
    test_concurrent_access();
    std::cout << "PASS: concurrent_access\n";
    std::cout << "All tests passed.\n";
    return 0;
}
