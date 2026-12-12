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

    // Returns the value if key exists, otherwise std::nullopt.
    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        items_.splice(items_.begin(), items_, it->second);
        return it->second->second;
    }

    // Inserts or updates key-value pair; evicts LRU if over capacity.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        if (items_.size() >= capacity_) {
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
        return map_.size();
    }

private:
    using ListIt = typename std::list<std::pair<K, V>>::iterator;
    std::size_t capacity_;
    std::list<std::pair<K, V>> items_;        // front = MRU, back = LRU
    std::unordered_map<K, ListIt> map_;
    mutable std::mutex mutex_;
};

int main() {
    // --- Test basic get/put ---
    {
        LRUCache<int, std::string> cache(3);
        assert(!cache.get(1).has_value());
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(3, "three");
        assert(cache.get(1).value() == "one");
        assert(cache.get(2).value() == "two");
        assert(cache.get(3).value() == "three");
        assert(cache.size() == 3);
    }

    // --- Test eviction order ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 1);
        cache.put(2, 2);
        cache.put(3, 3);
        // Access 1 to make it MRU, so 2 becomes LRU
        cache.get(1);
        cache.put(4, 4);  // evicts 2
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 1);
        assert(cache.get(3).value() == 3);
        assert(cache.get(4).value() == 4);
    }

    // --- Test update existing key ---
    {
        LRUCache<std::string, int> cache(2);
        cache.put("a", 1);
        cache.put("b", 2);
        cache.put("a", 10);  // update, makes "a" MRU
        assert(cache.get("a").value() == 10);
        cache.put("c", 3);   // evicts "b" (LRU)
        assert(!cache.get("b").has_value());
        assert(cache.get("a").value() == 10);
        assert(cache.get("c").value() == 3);
    }

    // --- Test erase ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2));
        assert(!cache.get(2).has_value());
        assert(cache.size() == 2);
        assert(!cache.erase(99));
        // After erase, 3 should be LRU
        cache.put(4, 40);  // evicts 3
        assert(!cache.get(3).has_value());
        assert(cache.get(1).value() == 10);
        assert(cache.get(4).value() == 40);
    }

    // --- Concurrent access from 4 threads ---
    {
        LRUCache<int, int> cache(50);
        constexpr int kIterations = 5000;

        std::thread t1([&]() {
            for (int i = 0; i < kIterations; ++i) {
                cache.put(i % 80, i);
                cache.get(i % 80);
            }
        });
        std::thread t2([&]() {
            for (int i = 0; i < kIterations; ++i) {
                cache.put(i % 60 + 10, i * 2);
                cache.get(i % 60 + 10);
            }
        });
        std::thread t3([&]() {
            for (int i = 0; i < kIterations; ++i) {
                cache.erase(i % 90);
                cache.put(i % 70 + 5, i * 3);
            }
        });
        std::thread t4([&]() {
            for (int i = 0; i < kIterations; ++i) {
                cache.get(i % 100);
                cache.put(i % 45 + 20, i * 4);
            }
        });

        t1.join();
        t2.join();
        t3.join();
        t4.join();

        // Cache should not exceed capacity
        assert(cache.size() <= 50);
    }

    return 0;
}
