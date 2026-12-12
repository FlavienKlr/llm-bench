#include <cassert>
#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <thread>
#include <string>

template<typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(size_t capacity) : capacity_(capacity) {}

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
            // Update existing key, move to front
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        if (items_.size() >= capacity_) {
            // Evict least recently used (back of list)
            map_.erase(items_.back().first);
            items_.pop_back();
        }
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

    size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return items_.size();
    }

    bool contains(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.find(key) != map_.end();
    }

private:
    size_t capacity_;
    std::mutex mutable mutex_;
    std::list<std::pair<K, V>> items_; // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

void testBasicGetPut() {
    LRUCache<int, std::string> cache(3);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");
    assert(cache.get(1).value() == "one");
    assert(cache.get(2).value() == "two");
    assert(cache.get(3).value() == "three");
    assert(!cache.get(4).has_value());
}

void testEviction() {
    LRUCache<int, int> cache(2);
    cache.put(1, 100);
    cache.put(2, 200);
    // Access key 1 to make it MRU
    cache.get(1);
    // Adding key 3 should evict key 2 (LRU)
    cache.put(3, 300);
    assert(cache.contains(1));
    assert(!cache.contains(2));
    assert(cache.get(3).value() == 300);
}

void testUpdateExistingKey() {
    LRUCache<std::string, int> cache(2);
    cache.put("a", 1);
    cache.put("b", 2);
    cache.put("a", 10); // Update existing
    assert(cache.get("a").value() == 10);
    assert(cache.size() == 2);
    // "a" is now MRU, so next eviction removes "b"
    cache.put("c", 3);
    assert(!cache.contains("b"));
    assert(cache.contains("a"));
}

void testErase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    assert(cache.erase(1));
    assert(!cache.contains(1));
    assert(!cache.erase(1)); // Already erased
    assert(cache.get(2).value() == 20);
}

void testEvictionOrder() {
    LRUCache<int, int> cache(3);
    cache.put(1, 1);
    cache.put(2, 2);
    cache.put(3, 3);
    // Access order: 1, 2, 3 -> LRU is 1
    // Touch 2, then add 4 -> evicts 3? No: after put(3), MRU=3, then=2, then=1
    // After get(2): MRU=2, then=3, then=1 -> LRU is 1
    cache.get(2);
    cache.put(4, 4); // Evicts 1
    assert(!cache.contains(1));
    assert(cache.contains(2));
    assert(cache.contains(3));
    assert(cache.contains(4));
}

void testConcurrentAccess() {
    LRUCache<int, int> cache(50);
    constexpr int numThreads = 4;
    constexpr int opsPerThread = 500;

    std::thread threads[numThreads];
    for (int t = 0; t < numThreads; ++t) {
        threads[t] = std::thread([&cache, t]() {
            for (int i = 0; i < opsPerThread; ++i) {
                int key = (t * opsPerThread + i) % 80;
                cache.put(key, key * 10);
                cache.get(key);
                if (i % 5 == 0) cache.erase(key);
                if (i % 7 == 0) cache.size();
            }
        });
    }
    for (auto& th : threads) th.join();
    // Just verify no crash / deadlock
    assert(cache.size() <= 50);
}

int main() {
    testBasicGetPut();
    testEviction();
    testUpdateExistingKey();
    testErase();
    testEvictionOrder();
    testConcurrentAccess();
    return 0;
}
