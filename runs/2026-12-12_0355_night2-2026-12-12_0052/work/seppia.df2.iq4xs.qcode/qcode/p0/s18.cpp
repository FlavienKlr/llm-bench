#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <thread>
#include <unordered_map>
#include <iostream>
#include <string>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    // Returns cached value or nullopt. Promotes item to most-recently-used.
    std::optional<V> get(const K& key) {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Promote: move to front of LRU list
        // We need write access for the list, so use upgrade pattern:
        lock.unlock();
        std::unique_lock<std::shared_mutex> wlock(mutex_);
        order_.splice(order_.begin(), order_, it->second.list_it);
        return it->second.value;
    }

    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing value and promote
            it->second.value = value;
            order_.splice(order_.begin(), order_, it->second.list_it);
            return;
        }
        // Evict if at capacity
        if (map_.size() >= capacity_) {
            auto& back = order_.back();
            map_.erase(back.key);
            order_.pop_back();
        }
        // Insert new item at front
        order_.emplace_front(Entry{key, value, order_.before_begin()});
        map_[key] = std::ref(order_.front());
    }

    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second.list_it);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return map_.size();
    }

private:
    struct Entry {
        K key;
        V value;
        std::list<std::pair<K, V>>::iterator list_it;
    };

    std::size_t capacity_;
    mutable std::shared_mutex mutex_;
    std::list<std::pair<K, V>> order_; // front = MRU, back = LRU
    // We store iterators into the list, but map_ maps key -> list entry ref
    // Simplified: use forward_list of Entries and map to iterator
    // Actually let's use a cleaner approach with list of Entry and map to list iterator

    // Re-implementation with clean list<Entry> + unordered_map<K, iterator>
    // The above has a problem: Entry stores its own iterator which is awkward.
    // Let me redo this properly.
    // Actually, let me scrap the above and use the standard pattern.
};

// Let me rewrite cleanly:

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front
        cache_.splice(cache_.begin(), cache_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            cache_.splice(cache_.begin(), cache_, it->second);
            return;
        }
        if (map_.size() >= capacity_) {
            map_.erase(cache_.back().first);
            cache_.pop_back();
        }
        cache_.emplace_front(key, value);
        map_[key] = cache_.begin();
    }

    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        cache_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return map_.size();
    }

private:
    std::size_t capacity_;
    mutable std::shared_mutex mutex_;
    std::list<std::pair<K, V>> cache_; // front=MRU, back=LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

void test_eviction_order() {
    LRUCache<int, std::string> cache(3);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");
    // Access 1 to make it recently used, then add 4 (evicts 2)
    assert(cache.get(1).value() == "one");
    cache.put(4, "four");
    assert(!cache.get(2).has_value());  // evicted
    assert(cache.get(1).has_value());
    assert(cache.get(3).has_value());
    assert(cache.get(4).has_value());
    std::cout << "PASS: eviction order\n";
}

void test_update_existing_key() {
    LRUCache<int, int> cache(2);
    cache.put(1, 100);
    cache.put(2, 200);
    cache.put(1, 999); // update
    assert(cache.get(1).value() == 999);
    assert(cache.size() == 2);
    // 1 is now MRU, so 2 should be evicted next
    cache.put(3, 300);
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 999);
    std::cout << "PASS: update existing key\n";
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.erase(2));
    assert(!cache.get(2).has_value());
    assert(!cache.erase(2)); // double erase
    assert(cache.size() == 2);
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
    std::cout << "PASS: erase\n";
}

void test_concurrent_access() {
    LRUCache<int, int> cache(50);
    // Pre-populate
    for (int i = 0; i < 50; ++i) cache.put(i, i * 10);

    auto worker = [&cache](int id) {
        for (int i = 0; i < 200; ++i) {
            int key = (id * 200 + i) % 100;
            cache.put(key, key + id);
            cache.get(key);
            if (i % 10 == 0) cache.erase(key + 1);
        }
    };

    std::thread t1(worker, 0);
    std::thread t2(worker, 1);
    std::thread t3(worker, 2);
    std::thread t4(worker, 3);
    t1.join(); t2.join(); t3.join(); t4.join();
    assert(cache.size() <= 50);
    std::cout << "PASS: concurrent access\n";
}

int main() {
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_concurrent_access();
    std::cout << "All tests passed.\n";
    return 0;
}
