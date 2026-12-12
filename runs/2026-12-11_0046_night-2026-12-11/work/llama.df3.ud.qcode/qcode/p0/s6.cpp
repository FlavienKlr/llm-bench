#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <thread>
#include <unordered_map>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        return it->second.second;
    }

    void getAndUpdate(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return;
        list_.splice(list_.begin(), list_, it->second.listIt);
    }

    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second.second = value;
            list_.splice(list_.begin(), list_, it->second.listIt);
            return;
        }
        if (map_.size() >= capacity_) {
            map_.erase(list_.back().first);
            list_.pop_back();
        }
        list_.push_front({key, value});
        map_[key] = {list_.begin(), value};
    }

    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second.listIt);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return map_.size();
    }

    bool contains(const K& key) const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return map_.find(key) != map_.end();
    }

private:
    struct Entry {
        typename std::list<std::pair<K, V>>::iterator listIt;
        V value;
    };

    std::size_t capacity_;
    mutable std::shared_mutex mutex_;
    std::list<std::pair<K, V>> list_;
    std::unordered_map<K, Entry> map_;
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
    assert(cache.size() == 3);
}

void testEvictionOrder() {
    LRUCache<int, int> cache(3);
    cache.put(1, 1);
    cache.put(2, 2);
    cache.put(3, 3);
    // Access 1 to make it recently used
    cache.get(1);
    // This should evict 2 (least recently used)
    cache.put(4, 4);
    assert(cache.contains(1));
    assert(!cache.contains(2));
    assert(cache.contains(3));
    assert(cache.contains(4));
    assert(cache.size() == 3);
}

void testEvictionAfterUpdate() {
    LRUCache<int, int> cache(3);
    cache.put(1, 1);
    cache.put(2, 2);
    cache.put(3, 3);
    // Update 1, making it most recently used
    cache.put(1, 10);
    // Evict 2 (now LRU)
    cache.put(4, 4);
    assert(cache.get(1).value() == 10);
    assert(!cache.contains(2));
    assert(cache.contains(3));
    assert(cache.contains(4));
}

void testUpdateExistingKey() {
    LRUCache<int, int> cache(2);
    cache.put(1, 1);
    cache.put(2, 2);
    cache.put(1, 100);  // update
    assert(cache.size() == 2);
    assert(cache.get(1).value() == 100);
    assert(cache.get(2).value() == 2);
    // Evict 2 since 1 was recently updated
    cache.put(3, 3);
    assert(!cache.contains(2));
    assert(cache.get(1).value() == 100);
}

void testErase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.erase(2));
    assert(!cache.contains(2));
    assert(cache.size() == 2);
    assert(!cache.erase(99));
    assert(cache.size() == 2);
    // After erasing 2, evicting order: 1 is oldest
    cache.put(4, 40);
    assert(!cache.contains(1));
    assert(cache.contains(3));
    assert(cache.contains(4));
}

void testEvictionWithGetUpdate() {
    LRUCache<int, int> cache(3);
    cache.put(1, 1);
    cache.put(2, 2);
    cache.put(3, 3);
    cache.getAndUpdate(2);  // move 2 to front via public method
    cache.put(4, 4);        // evict 1 (now LRU)
    assert(!cache.contains(1));
    assert(cache.contains(2));
    assert(cache.contains(3));
    assert(cache.contains(4));
}

void testCapacityOne() {
    LRUCache<int, int> cache(1);
    cache.put(1, 1);
    assert(cache.get(1).value() == 1);
    cache.put(2, 2);
    assert(!cache.contains(1));
    assert(cache.get(2).value() == 2);
    assert(cache.size() == 1);
}

void testConcurrentAccess() {
    LRUCache<int, int> cache(50);
    constexpr int numThreads = 4;
    constexpr int opsPerThread = 500;

    // Pre-populate
    for (int i = 0; i < 50; ++i) {
        cache.put(i, i);
    }

    std::thread threads[numThreads];
    for (int t = 0; t < numThreads; ++t) {
        threads[t] = std::thread([&cache, t]() {
            for (int i = 0; i < opsPerThread; ++i) {
                int key = (t * opsPerThread + i) % 200;
                if (i % 3 == 0) {
                    cache.put(key, key * 2);
                } else if (i % 3 == 1) {
                    cache.get(key);
                } else {
                    cache.erase(key);
                }
            }
        });
    }
    for (int t = 0; t < numThreads; ++t) {
        threads[t].join();
    }
    assert(cache.size() <= 50);
}

int main() {
    testBasicGetPut();
    testEvictionOrder();
    testEvictionAfterUpdate();
    testUpdateExistingKey();
    testErase();
    testEvictionWithGetUpdate();
    testCapacityOne();
    testConcurrentAccess();
    return 0;
}
