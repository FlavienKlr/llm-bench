#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <thread>
#include <unordered_map>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t cap) : capacity_(cap) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (order_.size() >= capacity_) {
            map_.erase(order_.back().first);
            order_.pop_back();
        }
        order_.emplace_front(key, value);
        map_[key] = order_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mu_);
        return map_.size();
    }

private:
    std::size_t capacity_;
    mutable std::mutex mu_;
    std::list<std::pair<K, V>> order_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Test basic put/get
    {
        LRUCache<int, std::string> cache(3);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(3, "three");
        assert(cache.get(1).value() == "one");
        assert(cache.get(2).value() == "two");
        assert(cache.get(3).value() == "three");
        assert(!cache.get(4).has_value());
    }

    // Test eviction order: accessing 1 makes 2 the LRU
    {
        LRUCache<int, std::string> cache(3);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(3, "three");
        cache.get(1);       // 1 is now most recently used
        cache.put(4, "four"); // evicts 2 (LRU)
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == "one");
        assert(cache.get(3).value() == "three");
        assert(cache.get(4).value() == "four");
    }

    // Test update of existing key moves it to front
    {
        LRUCache<int, std::string> cache(3);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(3, "three");
        cache.put(1, "ONE");  // update 1, makes 2 the LRU
        cache.put(4, "four"); // evicts 2
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == "ONE");
        assert(cache.get(3).value() == "three");
        assert(cache.get(4).value() == "four");
    }

    // Test erase
    {
        LRUCache<int, std::string> cache(3);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(3, "three");
        assert(cache.erase(2));
        assert(!cache.get(2).has_value());
        assert(!cache.erase(2));
        assert(cache.size() == 2);
        cache.put(4, "four");
        // LRU is now 1, evict 1
        assert(cache.get(1).has_value()); // still present after put(4)
        cache.get(3);
        cache.get(4);
        cache.put(5, "five"); // evicts 1 (LRU)
        assert(!cache.get(1).has_value());
    }

    // Concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        std::thread threads[4];
        for (int t = 0; t < 4; ++t) {
            threads[t] = std::thread([&cache, t]() {
                for (int i = 0; i < 500; ++i) {
                    int key = (t * 500 + i) % 200;
                    cache.put(key, key * 2);
                    auto val = cache.get(key);
                    if (val.has_value()) {
                        assert(val.value() == key * 2);
                    }
                    if (i % 10 == 0) {
                        cache.erase(key + 1);
                    }
                }
            });
        }
        for (auto& th : threads) th.join();
        // Cache should not exceed capacity
        assert(cache.size() <= 50);
    }

    return 0;
}
