#include <cassert>
#include <list>
#include <mutex>
#include <shared_mutex>
#include <thread>
#include <unordered_map>
#include <iostream>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    bool get(const K& key, V& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        // Move to front (most recently used)
        items_.splice(items_.begin(), items_, it->second.second);
        it->second.second = items_.begin();
        value = it->second.first;
        return true;
    }

    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing key
            it->second.first = value;
            items_.splice(items_.begin(), items_, it->second.second);
            it->second.second = items_.begin();
            return;
        }
        if (map_.size() == capacity_) {
            // Evict least recently used (back of list)
            map_.erase(items_.back().first);
            items_.pop_back();
        }
        items_.push_front(key);
        map_[key] = {value, items_.begin()};
    }

    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second.second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return map_.size();
    }

    bool contains(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        return map_.find(key) != map_.end();
    }

private:
    std::size_t capacity_;
    std::shared_mutex mutex_;
    std::list<K> items_; // front = MRU, back = LRU
    struct Entry { V value; typename std::list<K>::iterator listIt; };
    std::unordered_map<K, Entry> map_;
};

void test_eviction_order() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    // Access 1 to make it more recently used than 2
    int v;
    assert(cache.get(1, v));
    assert(v == 10);
    // Add 4, should evict 2 (LRU)
    cache.put(4, 40);
    assert(cache.size() == 3);
    assert(!cache.contains(2));
    assert(cache.contains(1));
    assert(cache.contains(3));
    assert(cache.contains(4));
}

void test_update_existing_key() {
    LRUCache<int, std::string> cache(2);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(1, "ONE");
    // Updating 1 makes it MRU, so 2 becomes LRU
    assert(cache.size() == 2);
    std::string s;
    assert(cache.get(1, s));
    assert(s == "ONE");
    // Evict 2 by adding 3
    cache.put(3, "three");
    assert(!cache.contains(2));
    assert(cache.contains(1));
    assert(cache.contains(3));
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.erase(2));
    assert(cache.size() == 2);
    assert(!cache.contains(2));
    assert(!cache.erase(99));
    int v;
    assert(cache.get(1, v));
    assert(v == 10);
}

void test_concurrent_access() {
    LRUCache<int, int> cache(50);
    constexpr int numThreads = 4;
    constexpr int opsPerThread = 1000;

    std::thread threads[numThreads];
    for (int t = 0; t < numThreads; ++t) {
        threads[t] = std::thread([&cache, t]() {
            for (int i = 0; i < opsPerThread; ++i) {
                int key = (t * opsPerThread + i) % 200;
                cache.put(key, i);
                int v;
                cache.get(key, v);
                if (i % 10 == 0) cache.erase(key);
            }
        });
    }
    for (auto& th : threads) th.join();
    // Just verify no crash and cache is valid
    assert(cache.size() <= 50);
}

int main() {
    test_eviction_order();
    std::cout << "eviction_order passed\n";
    test_update_existing_key();
    std::cout << "update_existing_key passed\n";
    test_erase();
    std::cout << "erase passed\n";
    test_concurrent_access();
    std::cout << "concurrent_access passed\n";
    std::cout << "All tests passed.\n";
    return 0;
}
