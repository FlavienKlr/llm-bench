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
        // We need mutable access for reordering, so upgrade isn't cheap.
        // Use unique lock instead for correctness.
        lock.unlock();
        std::unique_lock<std::shared_mutex> ulock(mutex_);
        it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        order_.erase(it->second.orderIt);
        order_.push_front({key, it->second.value});
        it->second.orderIt = order_.begin();
        return it->second.value;
    }

    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing key
            it->second.value = value;
            order_.erase(it->second.orderIt);
            order_.push_front({key, value});
            it->second.orderIt = order_.begin();
            return;
        }
        if (order_.size() >= capacity_) {
            // Evict least recently used (back)
            auto& back = order_.back();
            map_.erase(back.key);
            order_.pop_back();
        }
        order_.push_front({key, value});
        map_[key] = {value, order_.begin()};
    }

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

private:
    struct Entry {
        V value;
        typename std::list<std::pair<K, V>>::iterator orderIt;
    };
    std::size_t capacity_;
    mutable std::shared_mutex mutex_;
    std::list<std::pair<K, V>> order_; // front = MRU, back = LRU
    std::unordered_map<K, Entry> map_;
};

// ---- Unit Tests ----

void testEvictionOrder() {
    LRUCache<int, std::string> cache(3);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");
    // Access 1 to make it MRU: order (front->back) 1,3,2
    assert(cache.get(1).value() == "one");
    // Insert 4 evicts LRU which is 2
    cache.put(4, "four");
    assert(cache.get(2) == std::nullopt);
    assert(cache.get(3).value() == "three");
    assert(cache.get(4).value() == "four");
    assert(cache.get(1).value() == "one");
    assert(cache.size() == 3);
}

void testUpdateExistingKey() {
    LRUCache<std::string, int> cache(2);
    cache.put("a", 1);
    cache.put("b", 2);
    // Update "a" — should become MRU
    cache.put("a", 10);
    assert(cache.get("a").value() == 10);
    // Insert "c" evicts "b" (now LRU)
    cache.put("c", 3);
    assert(cache.get("b") == std::nullopt);
    assert(cache.get("a").value() == 10);
    assert(cache.get("c").value() == 3);
}

void testErase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 100);
    cache.put(2, 200);
    cache.put(3, 300);
    assert(cache.erase(2) == true);
    assert(cache.get(2) == std::nullopt);
    assert(cache.size() == 2);
    assert(cache.erase(99) == false);
    // Remaining keys still accessible
    assert(cache.get(1).value() == 100);
    assert(cache.get(3).value() == 300);
}

void testConcurrentAccess() {
    LRUCache<int, int> cache(50);
    constexpr int kThreads = 4;
    constexpr int kOps = 500;
    std::vector<std::thread> threads;
    for (int t = 0; t < kThreads; ++t) {
        threads.emplace_back([&cache, t]() {
            for (int i = 0; i < kOps; ++i) {
                int key = (t * kOps + i) % 100;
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
    // If we reach here without crash/UB, concurrency test passes
    assert(cache.size() <= 50);
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrentAccess();
    return 0;
}
