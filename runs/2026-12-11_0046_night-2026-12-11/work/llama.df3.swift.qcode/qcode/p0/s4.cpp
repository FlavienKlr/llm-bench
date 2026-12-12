#include <cassert>
#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        items_.splice(items_.begin(), items_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing key, move to front
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        if (items_.size() == capacity_) {
            // Evict least recently used (back)
            map_.erase(items_.back().first);
            items_.pop_back();
        }
        items_.emplace_front(key, value);
        map_[key] = items_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mu_);
        return items_.size();
    }

private:
    std::size_t capacity_;
    std::list<std::pair<K, V>> items_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
    mutable std::mutex mu_;
};

void test_eviction_order() {
    LRUCache<int, std::string> cache(3);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");
    // Access 1 to make it recently used
    assert(cache.get(1).value() == "one");
    // Add 4, should evict 2 (LRU)
    cache.put(4, "four");
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == "one");
    assert(cache.get(3).value() == "three");
    assert(cache.get(4).value() == "four");
}

void test_update_existing() {
    LRUCache<int, std::string> cache(2);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(1, "ONE");
    assert(cache.get(1).value() == "ONE");
    assert(cache.get(2).value() == "two");
    // Updating 1 should make it MRU; adding 3 evicts 2
    cache.put(3, "three");
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == "ONE");
}

void test_erase() {
    LRUCache<int, std::string> cache(3);
    cache.put(1, "one");
    cache.put(2, "two");
    assert(cache.erase(1));
    assert(!cache.erase(1)); // already erased
    assert(!cache.get(1).has_value());
    assert(cache.get(2).value() == "two");
    assert(cache.size() == 1);
}

void test_concurrent_access() {
    LRUCache<int, int> cache(50);
    // Seed some values
    for (int i = 0; i < 50; ++i) cache.put(i, i * 10);

    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t) {
        threads.emplace_back([&cache, t]() {
            for (int i = 0; i < 200; ++i) {
                int key = (t * 200 + i) % 100;
                cache.put(key, key * t + 1);
                cache.get(key);
                if (i % 10 == 0) cache.erase(key);
            }
        });
    }
    for (auto& th : threads) th.join();
    // Just verify no crash; size is valid
    assert(cache.size() <= 50);
}

int main() {
    test_eviction_order();
    test_update_existing();
    test_erase();
    test_concurrent_access();
    return 0;
}
