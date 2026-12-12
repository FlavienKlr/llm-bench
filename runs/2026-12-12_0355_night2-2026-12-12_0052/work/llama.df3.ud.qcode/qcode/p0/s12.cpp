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
        std::shared_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // We need to update list order, so we need a unique lock
        lock.unlock();
        std::unique_lock<std::shared_mutex> ulock(mutex_);
        // Re-check in case another thread erased it
        it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        items_.erase(it->second);
        items_.push_front({key, it->second->second});
        it->second = items_.begin();
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            items_.erase(it->second);
            items_.push_front({key, value});
            it->second = items_.begin();
            return;
        }
        if (map_.size() >= capacity_) {
            auto& last = items_.back();
            map_.erase(last.first);
            items_.pop_back();
        }
        items_.push_front({key, value});
        map_[key] = items_.begin();
    }

    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return map_.size();
    }

private:
    using ListType = std::list<std::pair<K, V>>;
    using ListIter = typename ListType::iterator;

    std::size_t capacity_;
    ListType items_;
    std::unordered_map<K, ListIter> map_;
    mutable std::shared_mutex mutex_;
};

// --- Helper to build a string key for concurrent tests ---
static std::string makeKey(int i) {
    std::ostringstream oss;
    oss << "key_" << i;
    return oss.str();
}

// --- Unit Tests ---

void testBasicGetPut() {
    LRUCache<int, int> cache(3);
    cache.put(1, 100);
    cache.put(2, 200);
    cache.put(3, 300);

    assert(cache.get(1).value() == 100);
    assert(cache.get(2).value() == 200);
    assert(cache.get(3).value() == 300);
    assert(!cache.get(99).has_value());
}

void testEvictionOrder() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);

    // Access key 1 to make it recently used
    cache.get(1);

    // Evict key 2 (least recently used)
    cache.put(4, 40);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
}

void testEvictionOrderAfterErase() {
    LRUCache<int, int> cache(2);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.erase(1);

    // Insert 3 — should not evict 2 since 1 is gone
    cache.put(3, 30);
    assert(!cache.get(1).has_value());
    assert(cache.get(2).value() == 20);
    assert(cache.get(3).value() == 30);
}

void testUpdateExistingKey() {
    LRUCache<std::string, int> cache(2);
    cache.put("a", 1);
    cache.put("b", 2);

    // Update "a" — now "b" is LRU
    cache.put("a", 99);
    assert(cache.get("a").value() == 99);

    // Insert "c" — should evict "b"
    cache.put("c", 3);
    assert(!cache.get("b").has_value());
    assert(cache.get("a").value() == 99);
    assert(cache.get("c").value() == 3);
}

void testEraseNonExistent() {
    LRUCache<int, int> cache(2);
    cache.put(1, 10);
    assert(!cache.erase(42));
    assert(cache.size() == 1);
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
    constexpr int kCapacity = 50;
    constexpr int kIterations = 500;
    constexpr int kNumThreads = 4;

    LRUCache<std::string, int> cache(kCapacity);

    // Seed some values
    for (int i = 0; i < kCapacity; ++i) {
        cache.put(makeKey(i), i);
    }

    std::vector<std::thread> threads;
    threads.reserve(kNumThreads);

    for (int t = 0; t < kNumThreads; ++t) {
        threads.emplace_back([&cache, t]() {
            for (int i = 0; i < kIterations; ++i) {
                int key = (t * kIterations + i) % (kCapacity * 3);
                std::string k = makeKey(key);

                // Mix of operations
                cache.put(k, key * 10);
                cache.get(k);
                if (i % 5 == 0) {
                    cache.erase(makeKey(key + 1));
                }
                // Verify size invariant
                assert(cache.size() <= static_cast<std::size_t>(kCapacity));
            }
        });
    }

    for (auto& th : threads) {
        th.join();
    }

    // After all threads finish, cache should be valid
    assert(cache.size() <= static_cast<std::size_t>(kCapacity));
}

int main() {
    testBasicGetPut();
    testEvictionOrder();
    testEvictionOrderAfterErase();
    testUpdateExistingKey();
    testEraseNonExistent();
    testCapacityOne();
    testConcurrentAccess();

    // Put assertion
    assert(true);

    return 0;
}
