#include <cassert>
#include <cstddef>
#include <iostream>
#include <list>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Thread-safe LRU cache. list_ front = most recently used, list_ back = eviction candidate.
template <typename K, typename V>
class LruCache {
public:
    explicit LruCache(std::size_t capacity) : capacity_(capacity) {}

    bool get(const K& key, V& out) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.splice(list_.begin(), list_, it->second);   // mark as most recently used
        out = it->second->second;
        return true;
    }

    bool contains(const K& key) {                         // does not affect recency
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.find(key) != map_.end();
    }

    void put(const K& key, const V& value) {
        if (capacity_ == 0) return;
        std::lock_guard<std::mutex> lock(mutex_);
        if (auto it = map_.find(key); it != map_.end()) { // existing key: in-place update
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        list_.emplace_front(key, value);
        map_.emplace(key, list_.begin());
        while (map_.size() > capacity_) {                 // evict least recently used
            map_.erase(list_.back().first);
            list_.pop_back();
        }
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() { std::lock_guard<std::mutex> l(mutex_); return map_.size(); }
    std::size_t capacity() const { return capacity_; }

    // Oldest -> newest ordering; used by the tests to verify eviction order.
    std::vector<K> orderOldestFirst() {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<K> out;
        out.reserve(list_.size());
        for (auto it = list_.rbegin(); it != list_.rend(); ++it) out.push_back(it->first);
        return out;
    }

private:
    const std::size_t capacity_;
    std::mutex mutex_;
    std::list<std::pair<K, V>> list_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

static void testEvictionOrder() {
    LruCache<int, std::string> cache(3);
    cache.put(1, "one"); cache.put(2, "two"); cache.put(3, "three");
    std::string v;
    assert(cache.get(1, v) && v == "one");   // 1 becomes most recent
    cache.put(4, "four");                    // evicts 2
    assert(!cache.contains(2));
    assert(cache.contains(1) && cache.contains(3) && cache.contains(4));
    assert(cache.size() == 3 && cache.capacity() == 3);
    assert((cache.orderOldestFirst() == std::vector<int>{3, 1, 4}));
    cache.put(5, "five");                    // evicts 3
    assert(!cache.contains(3) && cache.contains(5));
    assert((cache.orderOldestFirst() == std::vector<int>{1, 4, 5}));
    std::cout << "eviction order ok\n";
}

static void testUpdateExistingKey() {
    LruCache<int, int> cache(2);
    cache.put(1, 10); cache.put(2, 20);
    cache.put(1, 111);                       // update, no eviction, refreshes recency
    assert(cache.size() == 2);
    int v = 0;
    assert(cache.get(1, v) && v == 111);
    assert((cache.orderOldestFirst() == std::vector<int>{2, 1}));
    cache.put(3, 3);                         // 2 is now the victim
    assert(!cache.contains(2) && cache.contains(1) && cache.contains(3));
    assert((cache.orderOldestFirst() == std::vector<int>{1, 3}));
    std::cout << "update ok\n";
}

static void testErase() {
    LruCache<int, int> cache(3);
    cache.put(1, 1); cache.put(2, 2); cache.put(3, 3);
    assert(cache.erase(2));
    assert(cache.size() == 2 && !cache.contains(2));
    assert(!cache.erase(2) && !cache.erase(99));
    assert(cache.size() == 2);
    assert((cache.orderOldestFirst() == std::vector<int>{1, 3}));
    cache.put(4, 4);                         // frees a slot instead of evicting
    assert(cache.size() == 3 && cache.contains(1) && cache.contains(4));
    cache.put(5, 5);                         // evicts 1 (oldest)
    assert(!cache.contains(1) && cache.contains(3) && cache.contains(4) && cache.contains(5));
    std::cout << "erase ok\n";
}

static void testZeroCapacity() {
    LruCache<int, int> cache(0);
    cache.put(1, 1);
    assert(cache.size() == 0);
    int v = 7;
    assert(!cache.get(1, v) && !cache.contains(1));
    std::cout << "zero capacity ok\n";
}

static void testConcurrent() {
    const std::size_t kCapacity = 64;
    LruCache<int, int> cache(kCapacity);
    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t) {
        threads.emplace_back([&cache, t] {
            for (int i = 0; i < 5000; ++i) {
                const int key = t * 100000 + i % 500;    // disjoint key ranges per thread
                cache.put(key, i);
                int v = 0;
                cache.get(key, v);
                cache.get(key + 1, v);
                if (i % 7 == 0) cache.erase(key + 1);
                if (i % 50 == 0) assert(cache.size() <= cache.capacity());
            }
        });
    }
    for (auto& th : threads) th.join();
    assert(cache.size() <= kCapacity && cache.size() > 0);
    std::cout << "concurrent ok (size=" << cache.size() << ")\n";
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testZeroCapacity();
    testConcurrent();
    std::cout << "all tests passed\n";
    return 0;
}
