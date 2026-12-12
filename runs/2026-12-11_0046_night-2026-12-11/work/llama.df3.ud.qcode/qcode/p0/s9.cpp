#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <thread>
#include <unordered_map>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        items_.splice(items_.begin(), items_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing key
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        if (items_.size() >= capacity_) {
            // Evict least recently used (back of list)
            map_.erase(items_.back().first);
            items_.pop_back();
        }
        items_.push_front({key, value});
        map_[key] = items_.begin();
    }

    bool erase(const K& key) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock lock(mutex_);
        return map_.size();
    }

    std::size_t capacity() const { return capacity_; }

private:
    std::size_t capacity_;
    mutable std::shared_mutex mutex_;
    std::list<std::pair<K, V>> items_; // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // --- Test basic put/get ---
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

    // --- Test eviction order ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(3, 300);
        // Access 1 to make it MRU; now order: 1(MRU), 3, 2(LRU)
        cache.get(1);
        // Insert 4 -> evicts 2 (LRU)
        cache.put(4, 400);
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 100);
        assert(cache.get(3).value() == 300);
        assert(cache.get(4).value() == 400);
    }

    // --- Test eviction on capacity=1 ---
    {
        LRUCache<int, int> cache(1);
        cache.put(1, 10);
        cache.put(2, 20); // evicts 1
        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == 20);
    }

    // --- Test update of existing key ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        cache.put(1, 99); // update existing, moves 1 to MRU
        assert(cache.get(1).value() == 99);
        assert(cache.size() == 3);
        // Now order: 1(MRU), 3, 2(LRU). Insert 4 evicts 2.
        cache.put(4, 40);
        assert(!cache.get(2).has_value());
    }

    // --- Test erase ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        assert(cache.erase(1) == true);
        assert(cache.erase(1) == false); // already erased
        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == 20);
        assert(cache.size() == 1);
    }

    // --- Test erase frees slot ---
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.erase(1);
        cache.put(3, 30); // should not evict since size is now 1
        cache.put(4, 40); // evicts 2 (LRU)
        assert(cache.get(3).value() == 30);
        assert(cache.get(4).value() == 40);
        assert(!cache.get(2).has_value());
    }

    // --- Concurrent access from 4 threads ---
    {
        LRUCache<int, int> cache(50);
        constexpr int num_threads = 4;
        constexpr int ops_per_thread = 5000;

        std::thread threads[num_threads];
        for (int t = 0; t < num_threads; ++t) {
            threads[t] = std::thread([&cache, t]() {
                for (int i = 0; i < ops_per_thread; ++i) {
                    int key = (t * ops_per_thread + i) % 100;
                    cache.put(key, key * 10);
                    cache.get(key);
                    if (i % 7 == 0) {
                        cache.erase((key + 1) % 100);
                    }
                }
            });
        }
        for (auto& th : threads) th.join();

        // Sanity: cache size never exceeds capacity
        assert(cache.size() <= cache.capacity());
    }

    return 0;
}
