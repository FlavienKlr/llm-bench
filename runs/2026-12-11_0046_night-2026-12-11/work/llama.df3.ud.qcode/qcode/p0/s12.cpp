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
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {
        if (capacity_ == 0) throw std::invalid_argument("capacity must be > 0");
    }

    // Returns the cached value or nullopt if not present.
    // On hit, the key is promoted to most-recently-used.
    std::optional<V> get(const K& key) {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // We need to promote, so upgrade to unique lock.
        lock.unlock();
        std::unique_lock<std::shared_mutex> ulock(mutex_);
        // Re-check after upgrade (another thread may have erased it).
        it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second.orderIt);
        return it->second.value;
    }

    // Insert or update. If capacity exceeded, evict least-recently-used.
    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing value and promote.
            it->second.value = value;
            order_.splice(order_.begin(), order_, it->second.orderIt);
            return;
        }
        if (map_.size() >= capacity_) {
            // Evict the least-recently-used (back of list).
            auto& back = order_.back();
            map_.erase(back.key);
            order_.pop_back();
        }
        // Insert new entry at the front (most recently used).
        order_.push_front({key, value, order_.begin()});
        map_[key] = {value, order_.begin()};
        // Fix the iterator stored in the list node.
        map_[key].orderIt = order_.begin();
    }

    // Erase a key. Returns true if key existed.
    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second.orderIt);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return map_.size();
    }

    // Returns keys in order from most-recently-used to least-recently-used.
    std::vector<K> keysMRUtoLRU() const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        std::vector<K> result;
        result.reserve(order_.size());
        for (const auto& node : order_) result.push_back(node.key);
        return result;
    }

private:
    struct Node {
        K key;
        V value;
        typename std::list<Node>::iterator orderIt;
    };

    struct MapEntry {
        V value;
        typename std::list<Node>::iterator orderIt;
    };

    std::size_t capacity_;
    mutable std::shared_mutex mutex_;
    std::list<Node> order_;  // front = MRU, back = LRU
    std::unordered_map<K, MapEntry> map_;
};

// ---------- Unit Tests ----------

void testBasicPutAndGet() {
    LRUCache<int, std::string> cache(3);
    cache.put(1, "one");
    cache.put(2, "two");
    assert(cache.get(1).value() == "one");
    assert(cache.get(2).value() == "two");
    assert(!cache.get(3).has_value());
    assert(cache.size() == 2);
}

void testEvictionOrder() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    // Order: [3, 2, 1] (MRU first)
    // Access key 1 to promote it.
    assert(cache.get(1).value() == 10);
    // Order now: [1, 3, 2]
    // Insert 4 -> evicts 2 (LRU).
    cache.put(4, 40);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
    assert(cache.size() == 3);
}

void testUpdateExistingKey() {
    LRUCache<int, int> cache(2);
    cache.put(1, 100);
    cache.put(2, 200);
    // Update key 1, which promotes it.
    cache.put(1, 999);
    assert(cache.get(1).value() == 999);
    // Insert 3 -> evicts 2 (LRU).
    cache.put(3, 300);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 999);
    assert(cache.get(3).value() == 300);
}

void testErase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.erase(2));
    assert(!cache.erase(2));  // already erased
    assert(cache.size() == 2);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
}

void testCapacityOne() {
    LRUCache<int, int> cache(1);
    cache.put(1, 10);
    assert(cache.get(1).value() == 10);
    cache.put(2, 20);
    assert(!cache.get(1).has_value());
    assert(cache.get(2).value() == 20);
    assert(cache.size() == 1);
}

void testConcurrentAccess() {
    constexpr int kNumThreads = 4;
    constexpr int kOpsPerThread = 5000;
    LRUCache<int, int> cache(50);

    std::vector<std::thread> threads;
    threads.reserve(kNumThreads);

    for (int t = 0; t < kNumThreads; ++t) {
        threads.emplace_back([&cache, t]() {
            for (int i = 0; i < kOpsPerThread; ++i) {
                int key = (t * kOpsPerThread + i) % 200;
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

    // Basic sanity: size should not exceed capacity.
    assert(cache.size() <= 50);
}

void testKeysMRUtoLRU() {
    LRUCache<int, int> cache(4);
    cache.put(1, 1);
    cache.put(2, 2);
    cache.put(3, 3);
    cache.get(1);  // promote 1
    auto keys = cache.keysMRUtoLRU();
    // Expected: 1 (MRU), 3, 2
    assert(keys.size() == 3);
    assert(keys[0] == 1);
    assert(keys[1] == 3);
    assert(keys[2] == 2);
}

int main() {
    testBasicPutAndGet();
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testCapacityOne();
    testConcurrentAccess();
    testKeysMRUtoLRU();
    return 0;
}
