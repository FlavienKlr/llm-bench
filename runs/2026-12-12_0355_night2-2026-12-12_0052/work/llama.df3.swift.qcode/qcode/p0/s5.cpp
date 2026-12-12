#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <cassert>
#include <thread>
#include <string>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t cap) : cap_(cap) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        items_.splice(items_.begin(), items_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& val) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = val;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        if (items_.size() == cap_) {
            auto last = std::prev(items_.end());
            map_.erase(last->first);
            items_.pop_back();
        }
        items_.emplace_front(key, val);
        map_[key] = items_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lk(mu_);
        return items_.size();
    }

private:
    std::size_t cap_;
    mutable std::mutex mu_;
    std::list<std::pair<K, V>> items_; // front = MRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Test eviction order
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(3, 300);
        // Evict 1 (LRU), keep 2,3
        cache.put(4, 400);
        assert(cache.get(1) == std::nullopt);
        assert(cache.get(2) == 200);
        assert(cache.get(3) == 300);
        assert(cache.get(4) == 400);
    }

    // Test updates of existing keys
    {
        LRUCache<std::string, int> cache(2);
        cache.put("a", 1);
        cache.put("b", 2);
        cache.put("a", 10); // update "a"
        assert(cache.get("a") == 10);
        cache.put("c", 3); // evict "b" (LRU)
        assert(cache.get("b") == std::nullopt);
        assert(cache.get("a") == 10);
        assert(cache.get("c") == 3);
    }

    // Test erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.put(3, 3);
        assert(cache.erase(2) == true);
        assert(cache.get(2) == std::nullopt);
        assert(cache.size() == 2);
        // After erase, 1 becomes LRU
        cache.put(4, 4);
        assert(cache.get(1) == std::nullopt);
        assert(cache.get(3) == 3);
        assert(cache.get(4) == 4);
        assert(cache.erase(99) == false);
    }

    // Test concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        // Pre-fill
        for (int i = 0; i < 50; ++i) cache.put(i, i * 10);

        std::thread t1([&]() {
            for (int i = 0; i < 500; ++i) cache.put(i % 100, i);
        });
        std::thread t2([&]() {
            for (int i = 0; i < 500; ++i) cache.get(i % 100);
        });
        std::thread t3([&]() {
            for (int i = 0; i < 500; ++i) cache.erase(i % 80);
        });
        std::thread t4([&]() {
            for (int i = 0; i < 500; ++i) cache.put(i, i * 2);
        });
        t1.join(); t2.join(); t3.join(); t4.join();
        // Just verify cache is still functional
        cache.put(200, 999);
        assert(cache.get(200) == 999);
    }

    return 0;
}
