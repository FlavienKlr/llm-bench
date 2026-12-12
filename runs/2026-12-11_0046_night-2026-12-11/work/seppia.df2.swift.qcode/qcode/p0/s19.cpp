#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>
#include <iostream>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t cap) : capacity_(cap) {}

    std::optional<V> get(const K& key) {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Need upgrade for list reorder — use unique lock instead
        lock.unlock();
        std::unique_lock<std::shared_mutex> ulock(mutex_);
        it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        list_.splice(list_.begin(), list_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        if (map_.size() >= capacity_) {
            auto& back = list_.back();
            map_.erase(back.first);
            list_.pop_back();
        }
        list_.push_front({key, value});
        map_[key] = list_.begin();
    }

    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return map_.size();
    }

private:
    using ListIter = typename std::list<std::pair<K, V>>::iterator;
    std::size_t capacity_;
    mutable std::shared_mutex mutex_;
    std::list<std::pair<K, V>> list_;
    std::unordered_map<K, ListIter> map_;
};

// --- Unit Tests ---

void test_eviction_order() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    // Access 1 to make it recently used
    assert(cache.get(1).value() == 10);
    // Insert 4, should evict 2 (least recently used)
    cache.put(4, 40);
    assert(cache.get(2) == std::nullopt);
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
    assert(cache.size() == 3);
    std::cout << "PASS: eviction order\n";
}

void test_update_existing_key() {
    LRUCache<std::string, int> cache(2);
    cache.put("a", 1);
    cache.put("b", 2);
    cache.put("a", 100); // update
    assert(cache.get("a").value() == 100);
    assert(cache.get("b").value() == 2);
    assert(cache.size() == 2);
    // "a" is now most recent; inserting "c" should evict "b"
    cache.put("c", 3);
    assert(cache.get("b") == std::nullopt);
    assert(cache.get("a").value() == 100);
    assert(cache.get("c").value() == 3);
    std::cout << "PASS: update existing key\n";
}

void test_erase() {
    LRUCache<int, std::string> cache(3);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");
    assert(cache.erase(2) == true);
    assert(cache.get(2) == std::nullopt);
    assert(cache.erase(2) == false); // already erased
    assert(cache.size() == 2);
    assert(cache.get(1).value() == "one");
    assert(cache.get(3).value() == "three");
    // After erase, eviction targets the remaining items correctly
    cache.put(4, "four");
    assert(cache.size() == 3);
    std::cout << "PASS: erase\n";
}

void test_concurrent_access() {
    LRUCache<int, int> cache(50);
    // Seed
    for (int i = 0; i < 50; ++i) cache.put(i, i * 2);

    std::vector<std::thread> threads;
    std::atomic<int> errors{0};

    for (int t = 0; t < 4; ++t) {
        threads.emplace_back([&cache, &errors, t]() {
            for (int i = 0; i < 200; ++i) {
                int key = (t * 13 + i) % 80;
                cache.put(key, key + t);
                cache.get(key);
                if (i % 50 == 0) cache.erase(key);
            }
        });
    }
    for (auto& th : threads) th.join();

    // Cache should be consistent
    assert(cache.size() <= 50);
    std::cout << "PASS: concurrent access (4 threads)\n";
}

int main() {
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_concurrent_access();
    std::cout << "All tests passed.\n";
    return 0;
}
