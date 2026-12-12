#include <cassert>
#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <thread>
#include <string>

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
            // Update existing value and move to front
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        // Evict if at capacity
        if (items_.size() >= capacity_ && capacity_ > 0) {
            auto last = std::prev(items_.end());
            map_.erase(last->first);
            items_.pop_back();
        }
        if (capacity_ == 0) return; // Can't store anything
        // Insert new item at front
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

    std::size_t size() {
        std::lock_guard<std::mutex> lock(mutex_);
        return items_.size();
    }

    // Returns keys from most-recently-used to least-recently-used
    std::vector<K> keys() {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<K> result;
        result.reserve(items_.size());
        for (auto& item : items_) result.push_back(item.first);
        return result;
    }

private:
    std::size_t capacity_;
    std::mutex mutex_;
    std::list<std::pair<K, V>> items_; // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Test basic put and get
    {
        LRUCache<int, std::string> cache(3);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(3, "three");
        assert(cache.get(1) == "one");
        assert(cache.get(2) == "two");
        assert(cache.get(3) == "three");
        assert(cache.size() == 3);
    }

    // Test eviction order: accessing 1 makes 2 the LRU
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(3, 300);
        cache.get(1);           // 1 is now MRU; order (MRU→LRU): 1,3,2
        cache.put(4, 400);      // Evicts 2 (LRU)
        assert(cache.get(2) == std::nullopt);
        assert(cache.get(1) == 100);
        assert(cache.get(3) == 300);
        assert(cache.get(4) == 400);
    }

    // Test update of existing key
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(3, 300);
        cache.put(1, 999);      // Update key 1, moves to front
        assert(cache.get(1) == 999);
        assert(cache.size() == 3);
        // Now LRU is 2, next insert should evict 2
        cache.put(4, 400);
        assert(cache.get(2) == std::nullopt);
        assert(cache.get(1) == 999);
    }

    // Test erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2) == true);
        assert(cache.get(2) == std::nullopt);
        assert(cache.erase(99) == false);
        assert(cache.size() == 2);
        // After erase, order (MRU→LRU): 3,1; next insert should not evict
        cache.put(4, 40);       // At capacity-1? No, size is 2, capacity 3, so no eviction
        assert(cache.size() == 3);
        assert(cache.get(1) == 10);
    }

    // Test capacity 1
    {
        LRUCache<int, int> cache(1);
        cache.put(1, 10);
        assert(cache.get(1) == 10);
        cache.put(2, 20);      // Evicts 1
        assert(cache.get(1) == std::nullopt);
        assert(cache.get(2) == 20);
        assert(cache.size() == 1);
    }

    // Concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        std::thread threads[4];
        for (int t = 0; t < 4; ++t) {
            threads[t] = std::thread([&cache, t]() {
                for (int i = 0; i < 200; ++i) {
                    int key = t * 1000 + i;
                    cache.put(key, i);
                    cache.get(key);
                    if (i % 5 == 0) {
                        cache.erase(t * 1000 + i - 1);
                    }
                }
            });
        }
        for (auto& th : threads) th.join();
        // Program should not crash or deadlock; size should be <= 50
        assert(cache.size() <= 50);
    }

    return 0;
}
