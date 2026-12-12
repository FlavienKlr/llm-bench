#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <sstream>
#include <stdexcept>
#include <thread>
#include <unordered_map>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t cap) : capacity_(cap) {
        if (cap == 0) throw std::invalid_argument("capacity must be > 0");
    }

    // Returns the value for key, or nullopt if not present.
    std::optional<V> get(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used).
        order_.splice(order_.begin(), order_, it->second.orderIt);
        return it->second.value;
    }

    // Insert or update key with value; evicts LRU if over capacity.
    void put(const K& key, const V& value) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing value, move to front.
            it->second.value = value;
            order_.splice(order_.begin(), order_, it->second.orderIt);
            return;
        }
        if (order_.size() >= capacity_) {
            // Evict least recently used (back of list).
            map_.erase(order_.back().first);
            order_.pop_back();
        }
        order_.push_front({key, value});
        map_[key] = {order_.begin(), value};
    }

    // Erase key; returns true if key existed.
    bool erase(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second.orderIt);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock lock(mu_);
        return map_.size();
    }

    std::size_t capacity() const { return capacity_; }

private:
    struct Entry {
        typename std::list<std::pair<K, V>>::iterator orderIt;
        V value;
    };

    std::size_t capacity_;
    mutable std::shared_mutex mu_;
    std::list<std::pair<K, V>> order_; // front = MRU, back = LRU
    std::unordered_map<K, Entry> map_;
};

// ---- Helper to extract value or throw ----
template <typename K, typename V>
V require_get(LRUCache<K, V>& cache, const K& key) {
    auto val = cache.get(key);
    assert(val.has_value());
    return *val;
}

// ---- Tests ----

void test_basic_put_get() {
    LRUCache<int, std::string> cache(3);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");

    assert(require_get(cache, 1) == "one");
    assert(require_get(cache, 2) == "two");
    assert(require_get(cache, 3) == "three");
    assert(!cache.get(99).has_value());
}

void test_eviction_order() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);

    // Access 1 so it becomes MRU, making 2 the LRU.
    assert(require_get(cache, 1) == 10);

    // Insert 4 => should evict 2 (LRU).
    cache.put(4, 40);

    assert(!cache.get(2).has_value());
    assert(require_get(cache, 1) == 10);
    assert(require_get(cache, 3) == 30);
    assert(require_get(cache, 4) == 40);
    assert(cache.size() == 3);
}

void test_update_existing_key() {
    LRUCache<std::string, int> cache(2);
    cache.put("a", 1);
    cache.put("b", 2);

    // Update "a" — should not evict anything.
    cache.put("a", 100);
    assert(cache.size() == 2);
    assert(require_get(cache, "a") == 100);
    assert(require_get(cache, "b") == 2);

    // "b" is now LRU since "a" was recently updated/accessed.
    cache.put("c", 3);
    assert(!cache.get("b").has_value());
    assert(require_get(cache, "a") == 100);
    assert(require_get(cache, "c") == 3);
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);

    assert(cache.erase(2));
    assert(!cache.get(2).has_value());
    assert(cache.size() == 2);

    // Erasing non-existent key returns false.
    assert(!cache.erase(2));

    // After erase, remaining keys still accessible.
    assert(require_get(cache, 1) == 10);
    assert(require_get(cache, 3) == 30);
}

void test_concurrent_access() {
    constexpr int kNumThreads = 4;
    constexpr int kIterations = 500;
    LRUCache<int, int> cache(50);

    std::vector<std::thread> threads;
    threads.reserve(kNumThreads);

    for (int t = 0; t < kNumThreads; ++t) {
        threads.emplace_back([&cache, t]() {
            for (int i = 0; i < kIterations; ++i) {
                int key = t * kIterations + i;
                cache.put(key % 100, key);   // Insert/update
                cache.get(key % 100);        // Read (may or may not exist)
                if (i % 7 == 0) {
                    cache.erase(key % 100);  // Occasionally erase
                }
                assert(cache.size() <= cache.capacity());
            }
        });
    }

    for (auto& th : threads) th.join();

    // After all threads finish, cache must still be consistent.
    assert(cache.size() <= cache.capacity());
}

int main() {
    test_basic_put_get();
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_concurrent_access();
    return 0;
}
