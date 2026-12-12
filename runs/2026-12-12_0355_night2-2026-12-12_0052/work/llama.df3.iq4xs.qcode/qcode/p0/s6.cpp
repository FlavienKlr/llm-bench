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
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        list_.splice(list_.begin(), list_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing key
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        // Evict if at capacity
        if (list_.size() >= capacity_) {
            auto& back = list_.back();
            map_.erase(back.first);
            list_.pop_back();
        }
        // Insert new entry at front
        list_.emplace_front(key, value);
        map_[key] = list_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() {
        std::lock_guard<std::mutex> lock(mu_);
        return list_.size();
    }

    std::size_t capacity() const { return capacity_; }

private:
    std::size_t capacity_;
    std::mutex mu_;
    std::list<std::pair<K, V>> list_; // front = most recently used
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // --- Test eviction order ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        // Access key 1 to make it most recently used
        assert(cache.get(1).value() == 10);
        // Insert 4, should evict key 2 (LRU)
        cache.put(4, 40);
        assert(cache.get(2) == std::nullopt);
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
        assert(cache.get(4).value() == 40);
    }

    // --- Test updates of existing keys ---
    {
        LRUCache<std::string, int> cache(2);
        cache.put("a", 1);
        cache.put("b", 2);
        cache.put("a", 100); // update existing
        assert(cache.size() == 2);
        assert(cache.get("a").value() == 100);
        // "b" is now LRU, inserting "c" should evict "b"
        cache.put("c", 3);
        assert(cache.get("b") == std::nullopt);
        assert(cache.get("a").value() == 100);
        assert(cache.get("c").value() == 3);
    }

    // --- Test erase ---
    {
        LRUCache<int, std::string> cache(3);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(3, "three");
        assert(cache.size() == 3);
        assert(cache.erase(2) == true);
        assert(cache.size() == 2);
        assert(cache.get(2) == std::nullopt);
        assert(cache.erase(2) == false); // already erased
        assert(cache.get(1).value() == "one");
        assert(cache.get(3).value() == "three");
    }

    // --- Test capacity=1 edge case ---
    {
        LRUCache<int, int> cache(1);
        cache.put(1, 1);
        assert(cache.get(1).value() == 1);
        cache.put(2, 2);
        assert(cache.get(1) == std::nullopt);
        assert(cache.get(2).value() == 2);
    }

    // --- Test get on empty cache ---
    {
        LRUCache<int, int> cache(5);
        assert(cache.get(42) == std::nullopt);
        assert(cache.size() == 0);
    }

    // --- Concurrent access from 4 threads ---
    {
        LRUCache<int, int> cache(50);
        const int iterations = 2000;

        std::thread t1([&]() {
            for (int i = 0; i < iterations; ++i) {
                cache.put(i % 100, i);
                cache.get(i % 100);
            }
        });
        std::thread t2([&]() {
            for (int i = 0; i < iterations; ++i) {
                cache.get(i % 80);
                cache.put(i % 80, i * 2);
            }
        });
        std::thread t3([&]() {
            for (int i = 0; i < iterations; ++i) {
                cache.erase(i % 60);
                cache.put(i % 60, i * 3);
            }
        });
        std::thread t4([&]() {
            for (int i = 0; i < iterations; ++i) {
                cache.get((i + 40) % 100);
                cache.put((i + 40) % 100, i);
            }
        });

        t1.join();
        t2.join();
        t3.join();
        t4.join();

        // After concurrent ops, cache should be valid and within capacity
        assert(cache.size() <= 50);
    }

    return 0;
}
