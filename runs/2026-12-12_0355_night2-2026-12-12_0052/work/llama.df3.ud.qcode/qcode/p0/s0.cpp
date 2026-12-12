#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>
#include <iostream>

template<typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {
        if (capacity_ == 0) throw std::invalid_argument("capacity must be > 0");
    }

    std::optional<V> get(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        items_.splice(items_.begin(), items_, it->second.listIt);
        return it->second.value;
    }

    void put(const K& key, const V& value) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second.value = value;
            items_.splice(items_.begin(), items_, it->second.listIt);
            return;
        }
        if (items_.size() == capacity_) {
            auto last = items_.back();
            map_.erase(last.key);
            items_.pop_back();
        }
        items_.push_front({key, value});
        map_[key] = {value, items_.begin()};
    }

    bool erase(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second.listIt);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock lock(mu_);
        return map_.size();
    }

    bool contains(const K& key) {
        std::shared_lock lock(mu_);
        return map_.find(key) != map_.end();
    }

private:
    struct Entry { K key; V value; };
    struct ValNode { V value; typename std::list<Entry>::iterator listIt; };

    mutable std::shared_mutex mu_;
    std::size_t capacity_;
    std::list<Entry> items_;
    std::unordered_map<K, ValNode> map_;
};

// ─── Helpers for unit tests ───────────────────────────────────────────────────

static std::string i2s(int v) { return std::to_string(v); }

// ─── Tests ────────────────────────────────────────────────────────────────────

void test_basic_put_get() {
    LRUCache<int, std::string> cache(3);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");
    assert(cache.get(1).value_or("") == "one");
    assert(cache.get(2).value_or("") == "two");
    assert(cache.get(3).value_or("") == "three");
    assert(!cache.get(4).has_value());
}

void test_eviction_order() {
    LRUCache<int, int> cache(3);
    cache.put(1, 1);
    cache.put(2, 2);
    cache.put(3, 3);
    // Access key 1 to make it recently used
    cache.get(1);
    // Insert 4 → should evict key 2 (least recently used)
    cache.put(4, 4);
    assert(!cache.contains(2));
    assert(cache.get(1).has_value());
    assert(cache.get(3).has_value());
    assert(cache.get(4).has_value());
}

void test_update_existing_key() {
    LRUCache<int, int> cache(2);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(1, 100); // update
    assert(cache.get(1).value() == 100);
    assert(cache.size() == 2);
    // 1 is now most recently used, inserting 3 should evict 2
    cache.put(3, 30);
    assert(!cache.contains(2));
    assert(cache.get(1).value() == 100);
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 1);
    cache.put(2, 2);
    cache.put(3, 3);
    assert(cache.erase(2) == true);
    assert(!cache.contains(2));
    assert(cache.size() == 2);
    assert(cache.erase(99) == false);
}

void test_eviction_after_get() {
    LRUCache<int, int> cache(2);
    cache.put(1, 1);
    cache.put(2, 2);
    cache.get(1);  // 1 becomes most recently used
    cache.put(3, 3); // evicts 2
    assert(!cache.contains(2));
    assert(cache.get(1).has_value());
    assert(cache.get(3).has_value());
}

void test_concurrent_access() {
    LRUCache<int, int> cache(50);
    constexpr int numThreads = 4;
    constexpr int iterations = 1000;
    std::vector<std::thread> threads;

    for (int t = 0; t < numThreads; ++t) {
        threads.emplace_back([&cache, t]() {
            for (int i = 0; i < iterations; ++i) {
                int key = (t * iterations + i) % 200;
                cache.put(key, key * 10);
                cache.get(key);
                if (i % 7 == 0) cache.erase(key);
                cache.size();
            }
        });
    }
    for (auto& th : threads) th.join();
    // No crash or data race = pass
}

int main() {
    test_basic_put_get();
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_eviction_after_get();
    test_concurrent_access();
    std::cout << "All tests passed.\n";
    return 0;
}
