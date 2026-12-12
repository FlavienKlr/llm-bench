#include <list>
#include <vector>
#include <optional>
#include <unordered_map>
#include <shared_mutex>
#include <cassert>
#include <thread>
#include <string>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (order_.size() >= capacity_) {
            map_.erase(order_.back().first);
            order_.pop_back();
        }
        order_.push_front({key, value});
        map_[key] = order_.begin();
    }

    bool erase(const K& key) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock lock(mutex_);
        return map_.size();
    }

private:
    std::size_t capacity_;
    mutable std::shared_mutex mutex_;
    std::list<std::pair<K, V>> order_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

void test_eviction_order() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    // Access 1 to make it recently used
    cache.get(1);
    // Adding 4 should evict 2 (LRU)
    cache.put(4, 40);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
    assert(cache.size() == 3);
}

void test_update_existing_key() {
    LRUCache<int, std::string> cache(2);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(1, "ONE");
    assert(cache.get(1).value() == "ONE");
    assert(cache.size() == 2);
    // After update, 1 is most recent, so 2 is next to evict
    cache.put(3, "three");
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == "ONE");
    assert(cache.get(3).value() == "three");
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.erase(2) == true);
    assert(!cache.get(2).has_value());
    assert(cache.size() == 2);
    assert(cache.erase(99) == false);
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
}

void test_get_nonexistent() {
    LRUCache<std::string, double> cache(2);
    cache.put("a", 1.0);
    assert(!cache.get("b").has_value());
    assert(cache.get("a").value() == 1.0);
}

void test_capacity_one() {
    LRUCache<int, int> cache(1);
    cache.put(1, 100);
    assert(cache.get(1).value() == 100);
    cache.put(2, 200);
    assert(!cache.get(1).has_value());
    assert(cache.get(2).value() == 200);
}

void test_concurrent_access() {
    LRUCache<int, int> cache(50);
    const int numThreads = 4;
    const int iterations = 1000;
    std::vector<std::thread> threads;

    for (int t = 0; t < numThreads; ++t) {
        threads.emplace_back([&cache, t, iterations]() {
            for (int i = 0; i < iterations; ++i) {
                int key = (t * iterations + i) % 100;
                cache.put(key, key * 10 + t);
                cache.get(key);
                if (i % 3 == 0) {
                    cache.erase((key + 1) % 100);
                }
            }
        });
    }

    for (auto& t : threads) {
        t.join();
    }

    // After all threads finish, cache should have at most 50 entries
    assert(cache.size() <= 50);
}

void test_lru_after_get_in_concurrent() {
    LRUCache<int, int> cache(2);
    cache.put(1, 1);
    cache.put(2, 2);
    // Access 1, then add 3 -> should evict 2
    cache.get(1);
    cache.put(3, 3);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 1);
    assert(cache.get(3).value() == 3);
}

int main() {
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_get_nonexistent();
    test_capacity_one();
    test_lru_after_get_in_concurrent();
    test_concurrent_access();
    return 0;
}
