#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <cassert>
#include <thread>
#include <string>
#include <sstream>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        items_.splice(items_.begin(), items_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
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

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return items_.size();
    }

private:
    std::size_t capacity_;
    std::mutex mutable mutex_;
    std::list<std::pair<K, V>> items_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Test basic put/get
    LRUCache<int, int> cache(3);
    cache.put(1, 100);
    cache.put(2, 200);
    cache.put(3, 300);
    assert(cache.get(1).value() == 100);
    assert(cache.get(2).value() == 200);
    assert(cache.get(3).value() == 300);

    // Test eviction: capacity is 3, adding 4th evicts LRU
    // After gets above, order (MRU->LRU): 3, 2, 1
    cache.put(4, 400); // should evict 1 (LRU)
    assert(!cache.get(1).has_value());
    assert(cache.get(2).value() == 200);
    assert(cache.get(3).value() == 300);
    assert(cache.get(4).value() == 400);

    // Test update existing key
    cache.put(2, 999);
    assert(cache.get(2).value() == 999);
    assert(cache.size() == 3);

    // Test erase
    cache.erase(3);
    assert(!cache.get(3).has_value());
    assert(cache.size() == 2);
    assert(!cache.erase(99)); // erase non-existent

    // Test eviction order after updates (MRU->LRU after above: 2, 4)
    cache.put(3, 333);
    cache.put(4, 444); // evicts 2 (was LRU since 3 was accessed more recently)
    // Let's verify: after put(3,333) order: 3,4 ; then put(4,444) order: 4,3
    // Wait—put doesn't evict at size<cap. Let me restructure this test.
    // Reset with fresh cache for clear eviction order test
    LRUCache<int, int> c2(2);
    c2.put(1, 10);
    c2.put(2, 20);
    c2.get(1);       // order: 1, 2
    c2.put(3, 30);   // evicts 2, order: 3, 1
    assert(!c2.get(2).has_value());
    assert(c2.get(1).value() == 10);
    assert(c2.get(3).value() == 30);

    // Concurrent access test with 4 threads
    LRUCache<int, std::string> cc(50);
    std::thread threads[4];
    for (int t = 0; t < 4; t++) {
        threads[t] = std::thread([&cc, t]() {
            for (int i = 0; i < 500; i++) {
                int key = (t * 500 + i) % 100;
                cc.put(key, "t" + std::to_string(t) + "_" + std::to_string(i));
                auto val = cc.get(key);
                if (val.has_value()) {
                    assert(!val->empty());
                }
                cc.erase(key);
            }
        });
    }
    for (auto& th : threads) th.join();

    return 0;
}
