#include <list>
#include <unordered_map>
#include <optional>
#include <mutex>
#include <cassert>
#include <thread>
#include <string>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(size_t capacity) : capacity_(capacity) {}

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
            // Update existing value and move to front
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        if (items_.size() >= capacity_) {
            // Evict least recently used (back of list)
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

    size_t size() {
        std::lock_guard<std::mutex> lock(mu_);
        return items_.size();
    }

private:
    size_t capacity_;
    std::mutex mu_;
    std::list<std::pair<K, V>> items_; // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

void testEvictionOrder() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    // Access 1 to make it recently used: order is 1(MRU), 3, 2(LRU)
    cache.get(1);
    // Insert 4 evicts 2 (LRU)
    cache.put(4, 40);
    assert(cache.get(2) == std::nullopt);
    assert(cache.get(1) == std::optional<int>(10));
    assert(cache.get(3) == std::optional<int>(30));
    assert(cache.get(4) == std::optional<int>(40));
}

void testUpdateExisting() {
    LRUCache<int, std::string> cache(2);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(1, "ONE"); // update existing
    assert(cache.get(1) == std::optional<std::string>("ONE"));
    assert(cache.size() == 2);
    // After update, 1 is MRU, so inserting 3 evicts 2
    cache.put(3, "three");
    assert(cache.get(2) == std::nullopt);
    assert(cache.get(1) == std::optional<std::string>("ONE"));
    assert(cache.get(3) == std::optional<std::string>("three"));
}

void testErase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 100);
    cache.put(2, 200);
    cache.put(3, 300);
    assert(cache.erase(2) == true);
    assert(cache.get(2) == std::nullopt);
    assert(cache.size() == 2);
    assert(cache.erase(2) == false); // double erase
    assert(cache.get(1) == std::optional<int>(100));
    assert(cache.get(3) == std::optional<int>(300));
    // Cache should still work after erase
    cache.put(4, 400);
    assert(cache.size() == 3);
    // Evicts LRU which is 1 (since 2 was erased and access order was default)
    // After inserts 1,2,3 then erase 2, list is [3,1]. Put 4 evicts 1.
    assert(cache.get(1) == std::nullopt);
    assert(cache.get(3) == std::optional<int>(300));
    assert(cache.get(4) == std::optional<int>(400));
}

void testConcurrentAccess() {
    LRUCache<int, int> cache(50);
    // Pre-populate
    for (int i = 0; i < 50; ++i) cache.put(i, i * 10);

    auto worker = [&cache](int id) {
        for (int i = 0; i < 200; ++i) {
            int key = (i + id * 7) % 60; // some keys outside initial set
            if (i % 3 == 0) {
                cache.put(key, key + id);
            } else if (i % 3 == 1) {
                cache.get(key);
            } else {
                cache.erase(key);
            }
        }
    };

    std::thread t1(worker, 0);
    std::thread t2(worker, 1);
    std::thread t3(worker, 2);
    std::thread t4(worker, 3);
    t1.join(); t2.join(); t3.join(); t4.join();

    // After concurrent access, cache should still be valid and within capacity
    assert(cache.size() <= 50);
    // Smoke test: cache is still usable
    cache.put(999, 999);
    assert(cache.get(999) == std::optional<int>(999));
}

int main() {
    testEvictionOrder();
    testUpdateExisting();
    testErase();
    testConcurrentAccess();
    return 0;
}
