#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t cap) : cap_(cap) {}

    std::optional<V> get(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second.second);
        return it->second.first;
    }

    void put(const K& key, const V& value) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second.first = value;
            order_.splice(order_.begin(), order_, it->second.second);
            return;
        }
        if (order_.size() == cap_) {
            map_.erase(order_.back().first);
            order_.pop_back();
        }
        order_.push_front(key);
        map_[key] = {value, order_.begin()};
    }

    bool erase(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second.second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock lock(mu_);
        return map_.size();
    }

    bool contains(const K& key) const {
        std::shared_lock lock(mu_);
        return map_.count(key) > 0;
    }

private:
    std::size_t cap_;
    mutable std::shared_mutex mu_;
    std::list<K> order_;
    std::unordered_map<K, std::pair<V, typename std::list<K>::iterator>> map_;
};

// --- Unit Tests ---

void testEvictionOrder() {
    LRUCache<int, std::string> cache(3);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");
    // Evict 1 (least recently used)
    cache.put(4, "four");
    assert(!cache.get(1).has_value());
    assert(cache.get(2).value() == "two");
    assert(cache.get(3).value() == "three");
    assert(cache.get(4).value() == "four");
}

void testEvictionAfterGet() {
    LRUCache<int, int> cache(2);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.get(1);       // 1 becomes most recently used
    cache.put(3, 30);   // evict 2
    assert(cache.get(1).value() == 10);
    assert(!cache.get(2).has_value());
    assert(cache.get(3).value() == 30);
}

void testUpdateExistingKey() {
    LRUCache<std::string, int> cache(2);
    cache.put("a", 1);
    cache.put("b", 2);
    cache.put("a", 10); // update, a becomes most recent
    cache.put("c", 3);  // evict b
    assert(cache.get("a").value() == 10);
    assert(!cache.get("b").has_value());
    assert(cache.get("c").value() == 3);
    assert(cache.size() == 2);
}

void testErase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 100);
    cache.put(2, 200);
    assert(cache.erase(1) == true);
    assert(cache.erase(1) == false);
    assert(!cache.get(1).has_value());
    assert(cache.get(2).value() == 200);
    assert(cache.size() == 1);
}

void testConcurrentAccess() {
    LRUCache<int, int> cache(50);
    constexpr int numThreads = 4;
    constexpr int opsPerThread = 1000;

    std::thread workers[numThreads];
    for (int t = 0; t < numThreads; ++t) {
        workers[t] = std::thread([&cache, t]() {
            for (int i = 0; i < opsPerThread; ++i) {
                int key = (t * opsPerThread + i) % 200;
                cache.put(key, key * 10);
                cache.get(key);
                if (i % 7 == 0) cache.erase(key);
            }
        });
    }
    for (auto& w : workers) w.join();
    // Just verify it didn't crash and size is within bounds
    assert(cache.size() <= 50);
}

int main() {
    testEvictionOrder();
    testEvictionAfterGet();
    testUpdateExistingKey();
    testErase();
    testConcurrentAccess();
    return 0;
}
