#include <list>
#include <unordered_map>
#include <optional>
#include <shared_mutex>
#include <cassert>
#include <thread>
#include <string>

template<typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t cap) : cap_(cap) {}

    std::optional<V> get(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        items_.splice(items_.begin(), items_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing key
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        if (items_.size() >= cap_) {
            // Evict least recently used (back of list)
            map_.erase(items_.back().first);
            items_.pop_back();
        }
        items_.emplace_front(key, value);
        map_[key] = items_.begin();
    }

    bool erase(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() {
        std::shared_lock lock(mu_);
        return items_.size();
    }

private:
    std::size_t cap_;
    std::shared_mutex mu_;
    std::list<std::pair<K, V>> items_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

void test_eviction_order() {
    LRUCache<int, std::string> cache(3);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");
    // Access 1 to make it recently used
    cache.get(1);
    // Insert 4, should evict 2 (LRU)
    cache.put(4, "four");
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == "one");
    assert(cache.get(3).value() == "three");
    assert(cache.get(4).value() == "four");
}

void test_update_existing_key() {
    LRUCache<int, int> cache(2);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(1, 100); // update, no eviction
    assert(cache.size() == 2);
    assert(cache.get(1).value() == 100);
    assert(cache.get(2).value() == 20);
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 100);
    cache.put(2, 200);
    cache.put(3, 300);
    assert(cache.erase(2));
    assert(cache.size() == 2);
    assert(!cache.get(2).has_value());
    assert(!cache.erase(99)); // non-existent
    assert(cache.size() == 2);
    // Insert after erase
    cache.put(4, 400);
    assert(cache.size() == 3);
    assert(cache.get(4).value() == 400);
}

void test_capacity_one() {
    LRUCache<int, int> cache(1);
    cache.put(1, 10);
    cache.put(2, 20); // evicts 1
    assert(!cache.get(1).has_value());
    assert(cache.get(2).value() == 20);
}

void test_concurrent_access() {
    LRUCache<int, int> cache(50);
    // Pre-populate
    for (int i = 0; i < 50; ++i) cache.put(i, i * 10);

    std::thread threads[4];
    for (int t = 0; t < 4; ++t) {
        threads[t] = std::thread([&cache, t]() {
            for (int i = 0; i < 500; ++i) {
                int key = (t * 137 + i) % 100;
                cache.put(key, key + t);
                cache.get(key);
                if (i % 10 == 0) cache.erase(key);
            }
        });
    }
    for (auto& th : threads) th.join();
    // Just ensure no crash/deadlock; size should be <= 50
    assert(cache.size() <= 50);
}

int main() {
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_capacity_one();
    test_concurrent_access();
    return 0;
}
