#include <list>
#include <unordered_map>
#include <optional>
#include <shared_mutex>
#include <cassert>
#include <string>
#include <thread>
#include <vector>
#include <iostream>

template <typename Key, typename Value>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<Value> get(const Key& key) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        items_.splice(items_.begin(), items_, it->second);
        return it->second->second;
    }

    void put(const Key& key, const Value& value) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        if (items_.size() == capacity_) {
            auto last = items_.back();
            map_.erase(last.first);
            items_.pop_back();
        }
        items_.emplace_front(key, value);
        map_[key] = items_.begin();
    }

    bool erase(const Key& key) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock lock(mutex_);
        return items_.size();
    }

    bool contains(const Key& key) {
        std::unique_lock lock(mutex_);
        return map_.find(key) != map_.end();
    }

private:
    std::size_t capacity_;
    std::shared_mutex mutex_;
    std::list<std::pair<Key, Value>> items_;
    std::unordered_map<Key, typename std::list<std::pair<Key, Value>>::iterator> map_;
};

void testBasicGetPut() {
    LRUCache<int, std::string> cache(3);
    assert(!cache.get(1).has_value());
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");
    assert(cache.get(1).value() == "one");
    assert(cache.get(2).value() == "two");
    assert(cache.get(3).value() == "three");
    std::cout << "  testBasicGetPut passed\n";
}

void testEviction() {
    LRUCache<int, int> cache(3);
    cache.put(1, 100);
    cache.put(2, 200);
    cache.put(3, 300);
    // Access 1 to make it recently used
    cache.get(1);
    // Insert 4, should evict 2 (least recently used)
    cache.put(4, 400);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 100);
    assert(cache.get(3).value() == 300);
    assert(cache.get(4).value() == 400);
    std::cout << "  testEviction passed\n";
}

void testUpdateExisting() {
    LRUCache<int, int> cache(2);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(1, 99); // update existing
    assert(cache.get(1).value() == 99);
    assert(cache.size() == 2);
    // 1 was updated so 2 is now LRU
    cache.put(3, 30);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 99);
    assert(cache.get(3).value() == 30);
    std::cout << "  testUpdateExisting passed\n";
}

void testErase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 1);
    cache.put(2, 2);
    cache.put(3, 3);
    assert(cache.erase(2));
    assert(!cache.get(2).has_value());
    assert(cache.size() == 2);
    assert(!cache.erase(99));
    // After erase, 3 and 1 remain; insert 4 evicts 1
    cache.put(4, 4);
    assert(!cache.get(1).has_value());
    assert(cache.get(3).value() == 3);
    assert(cache.get(4).value() == 4);
    std::cout << "  testErase passed\n";
}

void testConcurrentAccess() {
    LRUCache<int, int> cache(50);
    // Pre-fill
    for (int i = 0; i < 50; ++i) cache.put(i, i * 10);

    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t) {
        threads.emplace_back([&cache, t]() {
            for (int i = 0; i < 500; ++i) {
                int key = (t * 17 + i) % 80;
                cache.put(key, key * t);
                cache.get(key);
                if (i % 5 == 0) cache.erase(key);
            }
        });
    }
    for (auto& th : threads) th.join();
    // If no crash/deadlock, concurrency test passes
    std::cout << "  testConcurrentAccess passed\n";
}

int main() {
    testBasicGetPut();
    testEviction();
    testUpdateExisting();
    testErase();
    testConcurrentAccess();
    std::cout << "All tests passed!\n";
    return 0;
}
