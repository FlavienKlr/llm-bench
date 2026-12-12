#include <cassert>
#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <thread>
#include <iostream>

template<typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t cap) : capacity_(cap) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        items_.splice(items_.begin(), items_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing key, move to front
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        if (items_.size() >= capacity_ && capacity_ > 0) {
            // Evict least recently used (back of list)
            map_.erase(items_.back().first);
            items_.pop_back();
        }
        if (capacity_ == 0) return; // cache size 0 means nothing stored
        items_.push_front({key, value});
        map_[key] = items_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mtx_);
        return map_.size();
    }

private:
    std::size_t capacity_;
    std::mutex mtx_;
    std::list<std::pair<K, V>> items_; // front = MRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

void test_basic_eviction() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.get(1).value() == 10); // 1 is now MRU
    cache.put(4, 40);                   // evicts 2 (LRU)
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
    assert(cache.size() == 3);
    std::cout << "  test_basic_eviction passed\n";
}

void test_update_existing() {
    LRUCache<std::string, int> cache(2);
    cache.put("a", 1);
    cache.put("b", 2);
    cache.put("a", 100); // update "a", now MRU
    assert(cache.get("a").value() == 100);
    cache.put("c", 3); // evicts "b" (LRU)
    assert(!cache.get("b").has_value());
    assert(cache.get("a").value() == 100);
    assert(cache.get("c").value() == 3);
    std::cout << "  test_update_existing passed\n";
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.erase(2) == true);
    assert(!cache.get(2).has_value());
    assert(cache.erase(2) == false);
    assert(cache.size() == 2);
    // After erase, remaining keys still work
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
    std::cout << "  test_erase passed\n";
}

void test_capacity_one() {
    LRUCache<int, int> cache(1);
    cache.put(1, 10);
    assert(cache.get(1).value() == 10);
    cache.put(2, 20); // evicts 1
    assert(!cache.get(1).has_value());
    assert(cache.get(2).value() == 20);
    std::cout << "  test_capacity_one passed\n";
}

void test_concurrent_access() {
    constexpr int kThreads = 4;
    constexpr int kOps = 500;
    LRUCache<int, int> cache(50);

    std::vector<std::thread> threads;
    for (int t = 0; t < kThreads; ++t) {
        threads.emplace_back([&cache, t]() {
            for (int i = 0; i < kOps; ++i) {
                int key = t * 1000 + i;
                if (i % 4 == 0) {
                    cache.put(key, key);
                } else if (i % 4 == 1) {
                    cache.get(key);
                } else if (i % 4 == 2) {
                    cache.erase(key);
                } else {
                    cache.get(key % 50);
                }
            }
        });
    }
    for (auto& th : threads) th.join();
    // No crash means thread-safety held
    std::cout << "  test_concurrent_access passed\n";
}

int main() {
    std::cout << "Running LRU Cache tests...\n";
    test_basic_eviction();
    test_update_existing();
    test_erase();
    test_capacity_one();
    test_concurrent_access();
    std::cout << "All tests passed.\n";
    return 0;
}
