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
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // move-to-front requires mutating the list, so we need unique lock
        lock.unlock();
        lock_shared_upgrade(mutex_);
        list_.splice(list_.begin(), list_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        if (list_.size() >= capacity_) {
            auto& back = list_.back();
            map_.erase(back.first);
            list_.pop_back();
        }
        list_.emplace_front(key, value);
        map_[key] = list_.begin();
    }

    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return list_.size();
    }

    std::size_t capacity() const { return capacity_; }

    // Returns keys from most-recent to least-recent (for testing eviction order)
    std::vector<K> order() const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        std::vector<K> result;
        for (auto& [k, v] : list_) result.push_back(k);
        return result;
    }

private:
    void lock_shared_upgrade(std::shared_mutex&) const {} // placeholder

    std::size_t capacity_;
    mutable std::shared_mutex mutex_;
    std::list<std::pair<K, V>> list_; // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

// Non-const get for move-to-front
template <typename K, typename V>
class LRUCache2 {
public:
    explicit LRUCache2(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::unique_lock<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        list_.splice(list_.begin(), list_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::unique_lock<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        if (list_.size() >= capacity_) {
            auto& back = list_.back();
            map_.erase(back.first);
            list_.pop_back();
        }
        list_.emplace_front(key, value);
        map_[key] = list_.begin();
    }

    bool erase(const K& key) {
        std::unique_lock<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::unique_lock<std::mutex> lock(mutex_);
        return list_.size();
    }

    std::size_t capacity() const { return capacity_; }

    std::vector<K> order() const {
        std::unique_lock<std::mutex> lock(mutex_);
        std::vector<K> result;
        for (auto& [k, v] : list_) result.push_back(k);
        return result;
    }

private:
    std::size_t capacity_;
    mutable std::mutex mutex_;
    std::list<std::pair<K, V>> list_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Test eviction order
    {
        LRUCache2<int, std::string> cache(3);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(3, "three");
        // Access 1 to make it MRU; order should be 1,3,2
        cache.get(1);
        cache.put(4, "four"); // evicts 2 (LRU)
        auto auto_order = cache.order();
        assert(auto_order.size() == 3);
        assert(auto_order[0] == 1);
        assert(auto_order[1] == 3);
        assert(auto_order[2] == 4);
        // 2 should be gone
        assert(!cache.get(2).has_value());
    }

    // Test update of existing key
    {
        LRUCache2<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(1, 100); // update
        assert(cache.get(1).value() == 100);
        assert(cache.size() == 2);
        // After update, 1 is MRU
        auto ord = cache.order();
        assert(ord[0] == 1);
        assert(ord[1] == 2);
    }

    // Test erase
    {
        LRUCache2<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2));
        assert(cache.size() == 2);
        assert(!cache.get(2).has_value());
        assert(!cache.erase(99)); // erase non-existent
    }

    // Test concurrent access from 4 threads
    {
        LRUCache2<int, int> cache(50);
        constexpr int kNumItems = 500;
        constexpr int kNumThreads = 4;

        std::thread threads[kNumThreads];
        for (int t = 0; t < kNumThreads; ++t) {
            threads[t] = std::thread([&cache, t]() {
                for (int i = 0; i < kNumItems; ++i) {
                    int key = (t * kNumItems + i) % 200;
                    cache.put(key, i);
                    cache.get(key);
                    if (i % 7 == 0) cache.erase(key);
                }
            });
        }
        for (auto& th : threads) th.join();
        assert(cache.size() <= cache.capacity());
    }

    // Eviction with capacity 1
    {
        LRUCache2<int, int> cache(1);
        cache.put(1, 100);
        assert(cache.get(1).value() == 100);
        cache.put(2, 200); // evicts 1
        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == 200);
        assert(cache.size() == 1);
    }

    return 0;
}
