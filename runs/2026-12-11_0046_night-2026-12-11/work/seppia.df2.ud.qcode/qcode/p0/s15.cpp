#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        list_.splice(list_.begin(), list_, it->second.second);
        it->second.second = list_.begin();
        return it->second.first;
    }

    void put(const K& key, const V& value) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second.first = value;
            list_.splice(list_.begin(), list_, it->second.second);
            it->second.second = list_.begin();
            return;
        }
        if (map_.size() >= capacity_) {
            map_.erase(list_.back().first);
            list_.pop_back();
        }
        list_.push_front(key);
        map_[key] = {value, list_.begin()};
    }

    bool erase(const K& key) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second.second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock lock(mutex_);
        return map_.size();
    }

    std::size_t capacity() const { return capacity_; }

private:
    struct Entry {
        V value;
        typename std::list<K>::iterator listIt;
    };
    std::size_t capacity_;
    mutable std::shared_mutex mutex_;
    std::list<K> list_;
    std::unordered_map<K, Entry> map_;
};

void testBasicGetPut() {
    LRUCache<int, std::string> cache(3);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");
    assert(cache.get(1).value() == "one");
    assert(cache.get(2).value() == "two");
    assert(cache.size() == 3);
    // non-existent key
    assert(!cache.get(99).has_value());
}

void testEvictionOrder() {
    LRUCache<int, int> cache(3);
    cache.put(1, 100);
    cache.put(2, 200);
    cache.put(3, 300);
    // Access 1 to make it recently used
    cache.get(1);
    // Add 4, should evict 2 (least recently used)
    cache.put(4, 400);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 100);
    assert(cache.get(3).value() == 300);
    assert(cache.get(4).value() == 400);
    assert(cache.size() == 3);
}

void testUpdateExistingKey() {
    LRUCache<std::string, int> cache(2);
    cache.put("a", 1);
    cache.put("b", 2);
    cache.put("a", 10); // update, no eviction
    assert(cache.size() == 2);
    assert(cache.get("a").value() == 10);
    // "b" is now LRU since "a" was just updated
    cache.put("c", 3);
    assert(!cache.get("b").has_value());
    assert(cache.get("a").value() == 10);
    assert(cache.get("c").value() == 3);
}

void testErase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.erase(2) == true);
    assert(!cache.get(2).has_value());
    assert(cache.size() == 2);
    assert(cache.erase(2) == false); // double erase returns false
    // After erase, space is available
    cache.put(4, 40);
    assert(cache.size() == 3);
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
}

void testEvictionChains() {
    LRUCache<int, int> cache(2);
    cache.put(1, 1);
    cache.put(2, 2);
    cache.get(1);   // 1 is MRU, 2 is LRU
    cache.put(3, 3); // evicts 2
    assert(!cache.get(2).has_value());
    cache.get(3);   // 3 is MRU, 1 is LRU
    cache.put(4, 4); // evicts 1
    assert(!cache.get(1).has_value());
    assert(cache.get(3).value() == 3);
    assert(cache.get(4).value() == 4);
}

void testCapacityOne() {
    LRUCache<int, int> cache(1);
    cache.put(1, 100);
    assert(cache.get(1).value() == 100);
    cache.put(2, 200);
    assert(!cache.get(1).has_value());
    assert(cache.get(2).value() == 200);
    cache.put(2, 300); // update
    assert(cache.get(2).value() == 300);
    assert(cache.size() == 1);
}

void testConcurrentAccess() {
    constexpr int kNumThreads = 4;
    constexpr int kIterations = 5000;
    LRUCache<int, int> cache(50);

    std::vector<std::thread> threads;
    for (int t = 0; t < kNumThreads; ++t) {
        threads.emplace_back([&cache, t]() {
            for (int i = 0; i < kIterations; ++i) {
                int key = (t * kIterations + i) % 200;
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
    // Just verify it didn't crash and size is within bounds
    assert(cache.size() <= cache.capacity());
}

void testStringKeys() {
    LRUCache<std::string, double> cache(3);
    cache.put("alpha", 1.1);
    cache.put("beta", 2.2);
    cache.put("gamma", 3.3);
    assert(cache.get("beta").value() == 2.2);
    cache.put("delta", 4.4); // evicts "alpha" (LRU after beta was accessed)
    assert(!cache.get("alpha").has_value());
    assert(cache.get("gamma").value() == 3.3);
    assert(cache.get("delta").value() == 4.4);
}

int main() {
    testBasicGetPut();
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testEvictionChains();
    testCapacityOne();
    testStringKeys();
    testConcurrentAccess();
    std::ostringstream oss;
    oss << "All tests passed.";
    // just use oss to ensure <sstream> is used
    assert(!oss.str().empty());
    return 0;
}
