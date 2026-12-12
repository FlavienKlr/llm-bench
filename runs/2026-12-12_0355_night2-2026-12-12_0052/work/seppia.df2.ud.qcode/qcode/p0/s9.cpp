#include <cassert>
#include <list>
#include <mutex>
#include <shared_mutex>
#include <sstream>
#include <thread>
#include <unordered_map>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    // Returns true if key was found.
    bool get(const K& key, V& value) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        // Move to front (most recently used)
        order_.splice(order_.begin(), order_, it->second);
        value = it->second->second;
        return true;
    }

    // Insert or update. Evicts LRU item if over capacity.
    void put(const K& key, const V& value) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (order_.size() >= capacity_) {
            auto& back = order_.back();
            map_.erase(back.first);
            order_.pop_back();
        }
        order_.push_front({key, value});
        map_[key] = order_.begin();
    }

    // Returns true if key existed and was erased.
    bool erase(const K& key) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() {
        std::shared_lock lock(mutex_);
        return map_.size();
    }

    std::size_t capacity() const { return capacity_; }

private:
    std::size_t capacity_;
    std::shared_mutex mutex_; // shared_mutex allows multiple concurrent readers if needed
    std::list<std::pair<K, V>> order_; // front = most recent, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

// --------------- Tests ---------------

void test_eviction_order() {
    LRUCache<int, int> cache(3);
    cache.put(1, 100);
    cache.put(2, 200);
    cache.put(3, 300);
    // Access 1 to make it recently used
    int v;
    assert(cache.get(1, v));
    assert(v == 100);
    // Adding 4 should evict 2 (LRU)
    cache.put(4, 400);
    assert(cache.get(1, v));
    assert(!cache.get(2, v));
    assert(cache.get(3, v) && v == 300);
    assert(cache.get(4, v) && v == 400);
}

void test_update_existing_key() {
    LRUCache<int, std::string> cache(2);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(1, "ONE"); // update
    int v;
    std::string s;
    // Use a string cache variant
    LRUCache<int, int> c2(2);
    c2.put(1, 10);
    c2.put(2, 20);
    c2.put(1, 99); // update
    assert(c2.get(1, v) && v == 99);
    assert(c2.size() == 2);
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 1);
    cache.put(2, 2);
    cache.put(3, 3);
    int v;
    assert(cache.erase(2));
    assert(!cache.get(2, v));
    assert(!cache.erase(2)); // already erased
    assert(cache.size() == 2);
    assert(cache.get(1, v) && v == 1);
    assert(cache.get(3, v) && v == 3);
}

void test_concurrent_access() {
    LRUCache<int, int> cache(50);
    constexpr int numThreads = 4;
    constexpr int opsPerThread = 1000;

    // Pre-fill
    for (int i = 0; i < 50; ++i) cache.put(i, i * 10);

    std::thread threads[numThreads];
    for (int t = 0; t < numThreads; ++t) {
        threads[t] = std::thread([&cache, t]() {
            for (int i = 0; i < opsPerThread; ++i) {
                int key = (t * opsPerThread + i) % 100;
                cache.put(key, key + t);
                int v;
                cache.get(key, v);
                if (i % 10 == 0) cache.erase(key);
            }
        });
    }
    for (auto& th : threads) th.join();
    // If we reach here without crash/data race, concurrency test passes
    assert(cache.size() <= cache.capacity());
}

int main() {
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_concurrent_access();
    // Additional: test capacity=1 edge case
    {
        LRUCache<int, int> cache(1);
        cache.put(1, 1);
        cache.put(2, 2); // evicts 1
        int v;
        assert(!cache.get(1, v));
        assert(cache.get(2, v) && v == 2);
    }
    return 0;
}
