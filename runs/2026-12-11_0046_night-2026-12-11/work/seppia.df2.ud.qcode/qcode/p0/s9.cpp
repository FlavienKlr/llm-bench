#include <cassert>
#include <list>
#include <mutex>
#include <shared_mutex>
#include <thread>
#include <unordered_map>
#include <optional>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t cap) : capacity_(cap) {}

    std::optional<V> get(const K& key) {
        std::shared_lock<std::shared_mutex> readLock; // will upgrade below
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        list_.splice(list_.begin(), list_, it->second.listIt);
        return it->second.value;
    }

    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing
            it->second.value = value;
            list_.splice(list_.begin(), list_, it->second.listIt);
            return;
        }
        if (map_.size() >= capacity_) {
            // Evict least recently used (back of list)
            auto& back = list_.back();
            map_.erase(back.first);
            list_.pop_back();
        }
        list_.push_front({key, value});
        map_[key] = {value, list_.begin()};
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

    bool contains(const K& key) {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return map_.find(key) != map_.end();
    }

private:
    struct Entry {
        V value;
        typename std::list<std::pair<K, V>>::iterator listIt;
    };
    std::size_t capacity_;
    mutable std::shared_mutex mutex_;
    std::list<std::pair<K, V>> list_; // front = MRU, back = LRU
    std::unordered_map<K, Entry> map_;
};

void testEvictionOrder() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.contains(1));
    assert(cache.contains(2));
    assert(cache.contains(3));
    // Access 1 to make it MRU, then insert 4 -> evicts 2 (LRU)
    assert(*cache.get(1) == 10);
    cache.put(4, 40);
    assert(!cache.contains(2));
    assert(*cache.get(1) == 10);
    assert(*cache.get(3) == 30);
    assert(*cache.get(4) == 40);
}

void testUpdateExistingKey() {
    LRUCache<int, int> cache(2);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(1, 99); // update
    assert(cache.size() == 2);
    assert(*cache.get(1) == 99);
    assert(*cache.get(2) == 20);
}

void testErase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.erase(2));
    assert(!cache.contains(2));
    assert(cache.size() == 2);
    assert(!cache.erase(99)); // not found
}

void testEvictionOnCapacityExceeded() {
    LRUCache<int, int> cache(2);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30); // evicts 1
    assert(!cache.contains(1));
    assert(*cache.get(2) == 20);
    assert(*cache.get(3) == 30);
}

void testConcurrentAccess() {
    constexpr int kCapacity = 100;
    constexpr int kNumKeys = 200;
    LRUCache<int, int> cache(kCapacity);

    // Pre-fill
    for (int i = 0; i < kCapacity; ++i) {
        cache.put(i, i * 10);
    }

    std::thread workers[4];
    for (int t = 0; t < 4; ++t) {
        workers[t] = std::thread([&cache, t]() {
            for (int i = 0; i < 500; ++i) {
                int key = (t * 131 + i * 7) % kNumKeys;
                cache.put(key, key + t);
                cache.get(key);
                if (i % 10 == 0) {
                    cache.erase(key);
                }
            }
        });
    }
    for (auto& th : workers) th.join();
    // No crash or deadlock = pass
    assert(cache.size() <= kCapacity);
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testEvictionOnCapacityExceeded();
    testConcurrentAccess();
    return 0;
}
