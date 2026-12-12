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
            // Update existing key, move to front
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        if (items_.size() >= capacity_) {
            // Evict least recently used (back of list)
            auto& back = items_.back();
            map_.erase(back.first);
            items_.pop_back();
        }
        items_.push_front({key, value});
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
    std::list<std::pair<K, V>> items_; // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Test eviction order
    {
        LRUCache<int, std::string> cache(3);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(3, "three");
        // Access 1 to make it MRU, then adding 4 evicts 2 (LRU)
        cache.get(1);
        cache.put(4, "four");
        assert(cache.get(1).has_value());
        assert(!cache.get(2).has_value()); // evicted
        assert(cache.get(3).has_value());
        assert(cache.get(4).has_value());
        assert(cache.size() == 3);
    }

    // Test updating existing keys
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(1, 110); // update
        assert(cache.get(1).value() == 110);
        assert(cache.size() == 2);
        // After update, 1 is MRU so 2 is LRU
        cache.put(3, 300); // evicts 2
        assert(!cache.get(2).has_value());
        assert(cache.get(1).has_value());
    }

    // Test erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2) == true);
        assert(!cache.get(2).has_value());
        assert(cache.erase(99) == false);
        assert(cache.size() == 2);
    }

    // Test concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        // Pre-fill some entries
        for (int i = 0; i < 50; ++i) cache.put(i, i * 10);

        std::thread t1([&]() {
            for (int i = 0; i < 1000; ++i) cache.put(i, i);
        });
        std::thread t2([&]() {
            for (int i = 0; i < 1000; ++i) cache.get(i);
        });
        std::thread t3([&]() {
            for (int i = 50; i < 1050; ++i) cache.erase(i);
        });
        std::thread t4([&]() {
            for (int i = 0; i < 1000; ++i) cache.put(i + 500, i);
        });

        t1.join();
        t2.join();
        t3.join();
        t4.join();

        // Cache should still be valid and respect capacity
        assert(cache.size() <= 50);
    }

    return 0;
}
