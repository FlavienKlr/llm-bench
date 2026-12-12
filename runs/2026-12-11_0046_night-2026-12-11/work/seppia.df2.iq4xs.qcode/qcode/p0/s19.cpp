#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>
#include <iostream>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Upgrade: move-to-front requires mutation, so we need unique lock
        lock.unlock();
        std::unique_lock<std::shared_mutex> ulock(mutex_);
        // Re-check after upgrade (another thread might have erased it)
        it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        list_.splice(list_.begin(), list_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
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

    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return list_.size();
    }

    std::size_t capacity() const { return capacity_; }

private:
    std::size_t capacity_;
    mutable std::shared_mutex mutex_;
    std::list<std::pair<K, V>> list_; // front = MRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

// --------------- Helpers ---------------

template <typename K, typename V>
std::string to_str(const LRUCache<K, V>&) { return ""; }

void test_eviction_order() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    // Order (MRU→LRU): 3, 2, 1
    assert(cache.get(1) == 10);
    // Order: 1, 3, 2
    cache.put(4, 40); // evicts 2
    assert(cache.get(2) == std::nullopt);
    assert(cache.get(1) == 10);
    assert(cache.get(3) == 30);
    assert(cache.get(4) == 40);
    std::cout << "  test_eviction_order PASSED\n";
}

void test_update_existing() {
    LRUCache<int, std::string> cache(2);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(1, "ONE"); // update, promotes 1
    assert(cache.get(1) == "ONE");
    cache.put(3, "three"); // evicts 2 (LRU)
    assert(cache.get(2) == std::nullopt);
    assert(cache.get(1) == "ONE");
    assert(cache.get(3) == "three");
    std::cout << "  test_update_existing PASSED\n";
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 100);
    cache.put(2, 200);
    cache.put(3, 300);
    assert(cache.erase(2) == true);
    assert(cache.get(2) == std::nullopt);
    assert(cache.erase(2) == false); // already gone
    assert(cache.size() == 2);
    cache.put(4, 400); // no eviction needed (size 2 < cap 3)
    assert(cache.size() == 3);
    assert(cache.get(1) == 100);
    assert(cache.get(3) == 300);
    assert(cache.get(4) == 400);
    std::cout << "  test_erase PASSED\n";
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
                int key = (t * 1000 + i) % 200;
                cache.put(key, key * 10 + t);
                auto val = cache.get(key);
                // val may be nullopt if evicted by another thread, that's fine
                (void)val;
                if (i % 10 == 0) {
                    cache.erase(key);
                }
            }
        });
    }

    for (auto& th : threads) th.join();

    // Basic sanity: cache should not exceed capacity
    assert(cache.size() <= cache.capacity());
    std::cout << "  test_concurrent_access PASSED\n";
}

void test_capacity_one() {
    LRUCache<int, int> cache(1);
    cache.put(1, 1);
    cache.put(2, 2); // evicts 1
    assert(cache.get(1) == std::nullopt);
    assert(cache.get(2) == 2);
    std::cout << "  test_capacity_one PASSED\n";
}

void test_size_and_empty() {
    LRUCache<int, int> cache(5);
    assert(cache.size() == 0);
    cache.put(1, 1);
    assert(cache.size() == 1);
    cache.erase(1);
    assert(cache.size() == 0);
    assert(cache.get(1) == std::nullopt);
    std::cout << "  test_size_and_empty PASSED\n";
}

int main() {
    std::cout << "Running LRU Cache tests...\n";
    test_eviction_order();
    test_update_existing();
    test_erase();
    test_capacity_one();
    test_size_and_empty();
    test_concurrent_access();
    std::cout << "All tests passed!\n";
    return 0;
}
