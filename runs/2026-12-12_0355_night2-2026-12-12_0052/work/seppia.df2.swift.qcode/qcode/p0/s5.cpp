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
    explicit LRUCache(std::size_t capacity) : cap_(capacity) {}

    std::optional<V> get(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        items_.splice(items_.begin(), items_, it->second.second);
        return it->second.first;
    }

    void put(const K& key, const V& value) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second.first = value;
            items_.splice(items_.begin(), items_, it->second.second);
            return;
        }
        if (map_.size() >= cap_) {
            map_.erase(items_.back().first);
            items_.pop_back();
        }
        items_.emplace_front(key, value);
        map_[key] = {value, items_.begin()};
    }

    bool erase(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second.second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock lock(mu_);
        return map_.size();
    }

private:
    struct Entry { V val; };
    using ListIt = typename std::list<std::pair<K, Entry>>::iterator;

    std::size_t cap_;
    mutable std::shared_mutex mu_;
    std::list<std::pair<K, Entry>> items_; // front = most recent
    std::unordered_map<K, std::pair<V, ListIt>> map_;
};

int main() {
    // --- Eviction order ---
    {
        LRUCache<int, std::string> cache(3);
        cache.put(1, "a");
        cache.put(2, "b");
        cache.put(3, "c");
        // Evict 1 (LRU) by inserting 4
        cache.put(4, "d");
        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == "b");
        assert(cache.get(3).value() == "c");
        assert(cache.get(4).value() == "d");
    }

    // --- Update existing key (moves to front, no eviction) ---
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(1, 100); // update, no eviction
        assert(cache.size() == 2);
        assert(cache.get(1).value() == 100);
        // Now 2 is LRU
        cache.put(3, 30);
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 100);
        assert(cache.get(3).value() == 30);
    }

    // --- Erase ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 1);
        cache.put(2, 2);
        assert(cache.erase(1));
        assert(!cache.get(1).has_value());
        assert(!cache.erase(1)); // double erase returns false
        assert(cache.size() == 1);
    }

    // --- Concurrent access from 4 threads ---
    {
        LRUCache<int, int> cache(50);
        // Pre-populate
        for (int i = 0; i < 50; ++i) cache.put(i, i * 10);

        std::thread threads[4];
        for (int t = 0; t < 4; ++t) {
            threads[t] = std::thread([&cache, t]() {
                for (int i = 0; i < 200; ++i) {
                    int key = (t * 13 + i * 7) % 80;
                    cache.put(key, key + t);
                    cache.get(key);
                    if (i % 3 == 0) cache.erase(key);
                }
            });
        }
        for (auto& th : threads) th.join();
        // Just verifying no crash / data race (run under TSAN to be sure)
        assert(cache.size() <= 50);
    }

    std::ostringstream oss;
    oss << "All LRU cache tests passed.\n";
    // std::cout not needed; assert output is sufficient
    (void)oss.str();
    return 0;
}
