#include <cassert>
#include <list>
#include <mutex>
#include <shared_mutex>
#include <thread>
#include <unordered_map>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t cap) : cap_(cap) {}

    // Returns pointer to value if found; otherwise nullptr.
    // Moves accessed key to front (most-recently-used).
    V* get(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return nullptr;
        // Move to front of list
        order_.splice(order_.begin(), order_, it->second);
        return &(it->second.second);
    }

    // Insert or update key-value pair. Evicts LRU if over capacity.
    void put(const K& key, const V& value) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing
            it->second.second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        // Evict if at capacity
        if (map_.size() >= cap_) {
            auto& back = order_.back();
            map_.erase(back.first);
            order_.pop_back();
        }
        order_.emplace_front(key, value);
        map_[key] = order_.begin();
    }

    // Erase a key. Returns true if key existed.
    bool erase(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock lock(mu_);
        return map_.size();
    }

    std::size_t capacity() const { return cap_; }

private:
    std::size_t cap_;
    mutable std::shared_mutex mu_;
    std::unordered_map<K, std::pair<typename std::list<std::pair<K, V>>::iterator, V>> map_;
    std::list<std::pair<K, V>> order_; // front = MRU, back = LRU
};

int main() {
    // --- Test basic put/get ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(3, 300);
        assert(cache.get(1) && *cache.get(1) == 100);
        assert(cache.get(2) && *cache.get(2) == 200);
        assert(cache.get(3) && *cache.get(3) == 300);
        assert(cache.get(4) == nullptr);
        assert(cache.size() == 3);
    }

    // --- Test eviction order (LRU evicted) ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        // Access 1 to make it MRU, so 2 becomes LRU
        cache.get(1);
        // Insert 4 -> should evict 2 (LRU)
        cache.put(4, 40);
        assert(cache.get(2) == nullptr); // evicted
        assert(cache.get(1) != nullptr);
        assert(cache.get(3) != nullptr);
        assert(cache.get(4) != nullptr);
    }

    // --- Test update existing key ---
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(1, 99); // update
        assert(cache.size() == 2);
        assert(*cache.get(1) == 99);
        // 1 is now MRU, 2 is LRU
        cache.put(3, 30); // evicts 2
        assert(cache.get(2) == nullptr);
        assert(*cache.get(1) == 99);
        assert(*cache.get(3) == 30);
    }

    // --- Test erase ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2));
        assert(!cache.erase(2)); // already erased
        assert(cache.get(2) == nullptr);
        assert(cache.size() == 2);
        assert(*cache.get(1) == 10);
        assert(*cache.get(3) == 30);
    }

    // --- Test eviction with access patterns ---
    {
        LRUCache<int, std::string> cache(2);
        cache.put(1, std::string("one"));
        cache.put(2, std::string("two"));
        cache.get(1);         // 1 is MRU
        cache.put(3, std::string("three")); // evict 2
        assert(cache.get(2) == nullptr);
        assert(*cache.get(1) == "one");
        assert(*cache.get(3) == "three");
    }

    // --- Concurrent access from 4 threads ---
    {
        LRUCache<int, int> cache(50);
        constexpr int kThreads = 4;
        constexpr int kOps = 500;

        std::thread workers[kThreads];
        for (int t = 0; t < kThreads; ++t) {
            workers[t] = std::thread([&cache, t]() {
                for (int i = 0; i < kOps; ++i) {
                    int key = (t * kOps + i) % 100;
                    cache.put(key, key * 10 + t);
                    cache.get(key);
                    if (i % 5 == 0) cache.erase(key + 1);
                }
            });
        }
        for (auto& th : workers) th.join();
        // Should not crash; size within bounds
        assert(cache.size() <= 50);
    }

    return 0;
}
