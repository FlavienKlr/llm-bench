#include <list>
#include <vector>
#include <unordered_map>
#include <optional>
#include <mutex>
#include <cassert>
#include <thread>
#include <string>
#include <random>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move accessed item to front (most recently used)
        items_.splice(items_.begin(), items_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing key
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

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return items_.size();
    }

    std::size_t capacity() const { return capacity_; }

private:
    std::size_t capacity_;
    std::mutex mutex_;
    std::list<std::pair<K, V>> items_; // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

void test_eviction_order() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    // Access 1 to make it recently used
    assert(cache.get(1).value() == 10);
    // Insert 4 -> should evict 2 (LRU)
    cache.put(4, 40);
    assert(cache.get(2) == std::nullopt);
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
}

void test_update_existing() {
    LRUCache<int, std::string> cache(2);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(1, "ONE"); // update
    assert(cache.size() == 2);
    assert(cache.get(1).value() == "ONE");
    // Key 1 is now MRU, key 2 is LRU
    cache.put(3, "three"); // evicts 2
    assert(cache.get(2) == std::nullopt);
    assert(cache.get(1).value() == "ONE");
    assert(cache.get(3).value() == "three");
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 100);
    cache.put(2, 200);
    cache.put(3, 300);
    assert(cache.erase(2) == true);
    assert(cache.size() == 2);
    assert(cache.get(2) == std::nullopt);
    assert(cache.erase(99) == false);
    cache.put(4, 400); // no eviction needed, size=2 < 3
    assert(cache.get(1).value() == 100);
    assert(cache.get(3).value() == 300);
    assert(cache.get(4).value() == 400);
}

void test_concurrent_access() {
    LRUCache<int, int> cache(50);
    constexpr int kNumThreads = 4;
    constexpr int kOps = 1000;

    std::vector<std::thread> threads;
    threads.reserve(kNumThreads);

    for (int t = 0; t < kNumThreads; ++t) {
        threads.emplace_back([&cache, t]() {
            std::mt19937 rng(static_cast<unsigned>(t));
            for (int i = 0; i < kOps; ++i) {
                int key = static_cast<int>(rng() % 200);
                if (rng() % 3 == 0) {
                    cache.erase(key);
                } else {
                    cache.get(key);
                    cache.put(key, key * 10 + t);
                }
            }
        });
    }

    for (auto& th : threads) th.join();
    // Basic sanity: cache should not exceed capacity
    assert(cache.size() <= cache.capacity());
}

int main() {
    test_eviction_order();
    test_update_existing();
    test_erase();
    test_concurrent_access();
    return 0;
}
