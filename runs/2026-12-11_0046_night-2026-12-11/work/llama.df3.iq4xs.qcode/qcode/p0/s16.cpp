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
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    // Returns the value if key exists, otherwise std::nullopt.
    // Promotes the key to most-recently-used.
    std::optional<V> get(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        list_.splice(list_.begin(), list_, it->second.splice_iter);
        return it->second.value;
    }

    // Insert or update key. Evicts LRU entry if capacity exceeded.
    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing
            it->second.value = value;
            list_.splice(list_.begin(), list_, it->second.splice_iter);
            return;
        }
        // Evict if at capacity
        if (list_.size() >= capacity_ && capacity_ > 0) {
            map_.erase(list_.back().first);
            list_.pop_back();
        }
        if (capacity_ == 0) return; // Don't store anything
        list_.push_front({key, value});
        map_[key] {value, list_.begin()};
    }

    // Erase key. Returns true if key existed.
    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second.splice_iter);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lock(mu_);
        return list_.size();
    }

    std::size_t capacity() const { return capacity_; }

private:
    struct Entry {
        K first;
        V second;
    };

    struct Value {
        V value;
        typename std::list<Entry>::iterator splice_iter;
    };

    std::size_t capacity_;
    mutable std::shared_mutex mu_;
    std::list<Entry> list_; // front = most recently used
    std::unordered_map<K, Value> map_;
};

// --------------- Unit Tests ---------------

void test_eviction_order() {
    LRUCache<int, std::string> cache(3);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");
    // Access 1 to make it recently used
    assert(cache.get(1).value_or("") == "one");
    // Insert 4, should evict 2 (LRU)
    cache.put(4, "four");
    assert(cache.get(2) == std::nullopt);
    assert(cache.get(1).value_or("") == "one");
    assert(cache.get(3).value_or("") == "three");
    assert(cache.get(4).value_or("") == "four");
    std::cout << "  test_eviction_order PASSED\n";
}

void test_update_existing_key() {
    LRUCache<std::string, int> cache(2);
    cache.put("a", 1);
    cache.put("b", 2);
    // Update "a"
    cache.put("a", 10);
    assert(cache.get("a").value_or(0) == 10);
    // "a" is now most recent, "b" is LRU
    cache.put("c", 3);
    assert(cache.get("b") == std::nullopt);
    assert(cache.get("a").value_or(0) == 10);
    assert(cache.get("c").value_or(0) == 3);
    std::cout << "  test_update_existing_key PASSED\n";
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 100);
    cache.put(2, 200);
    cache.put(3, 300);
    assert(cache.erase(2) == true);
    assert(cache.get(2) == std::nullopt);
    assert(cache.erase(2) == false);
    assert(cache.size() == 2);
    // After erase, evicting should remove 1 next
    cache.put(4, 400);
    assert(cache.get(1) == std::nullopt);
    assert(cache.get(3).value_or(0) == 300);
    std::cout << "  test_erase PASSED\n";
}

void test_concurrent_access() {
    LRUCache<int, int> cache(50);
    const int num_threads = 4;
    const int ops_per_thread = 1000;

    std::vector<std::thread> threads;
    for (int t = 0; t < num_threads; ++t) {
        threads.emplace_back([&cache, t]() {
            for (int i = 0; i < ops_per_thread; ++i) {
                int key = (t * ops_per_thread + i) % 80;
                if (i % 4 == 0) {
                    cache.erase(key);
                } else {
                    cache.put(key, key * 10);
                }
                // Read — may or may not find the key
                auto val = cache.get(key);
                (void)val;
            }
        });
    }
    for (auto& th : threads) th.join();
    // Just verify cache is still usable after concurrent ops
    assert(cache.size() <= cache.capacity());
    std::cout << "  test_concurrent_access PASSED\n";
}

void test_get_promotes() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    // Access key 1 to promote it
    cache.get(1);
    // Insert 4, should evict 2 (now LRU)
    cache.put(4, 40);
    assert(cache.get(1).value_or(0) == 10);
    assert(cache.get(2) == std::nullopt);
    std::cout << "  test_get_promotes PASSED\n";
}

int main() {
    std::cout << "Running LRU Cache tests...\n";
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_get_promotes();
    test_concurrent_access();
    std::cout << "All tests PASSED.\n";
    return 0;
}
