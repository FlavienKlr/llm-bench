#include <cassert>
#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <variant>
#include <string>
#include <thread>
#include <vector>
#include <iostream>

template<typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    // Get value by key; returns std::nullopt if not found.
    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        items_.splice(items_.begin(), items_, it->second);
        return it->second->second;
    }

    // Insert or update a key-value pair; evicts LRU if over capacity.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        if (items_.size() == capacity_) {
            // Evict least recently used (back)
            auto& back = items_.back();
            map_.erase(back.first);
            items_.pop_back();
        }
        items_.emplace_front(key, value);
        map_[key] = items_.begin();
    }

    // Erase a key; returns true if key existed.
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

    std::size_t capacity() const { return capacity_; }

private:
    std::size_t capacity_;
    mutable std::mutex mutex_;
    std::list<std::pair<K, V>> items_; // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

// Helper: thread-safe get for testing concurrency (uses same cache)
void worker(LRUCache<int, std::string>& cache, int id, int iterations) {
    for (int i = 0; i < iterations; ++i) {
        int key = (id * 7 + i * 3) % 50;
        cache.put(key, "t" + std::to_string(id) + "_i" + std::to_string(i));
        auto val = cache.get(key);
        // val should always be present right after put
        assert(val.has_value());
        int key2 = (id * 11 + i * 5) % 30;
        auto v2 = cache.get(key2);
        // May or may not exist, just exercising the path
        (void)v2;
    }
}

int main() {
    // --- Test 1: Basic put and get ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(3, 300);
        assert(cache.get(1).value() == 100);
        assert(cache.get(2).value() == 200);
        assert(cache.get(3).value() == 300);
    }

    // --- Test 2: Eviction order ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        // Access key 1 to make it MRU; order is now 1(MRU), 3, 2(LRU)
        cache.get(1);
        // Insert 4 -> evicts 2 (LRU)
        cache.put(4, 40);
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
        assert(cache.get(4).value() == 40);
        assert(cache.size() == 3);
    }

    // --- Test 3: Update existing key ---
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        // Update key 1; should not increase size
        cache.put(1, 99);
        assert(cache.size() == 2);
        assert(cache.get(1).value() == 99);
        // Key 1 is now MRU, so next eviction targets 2
        cache.put(3, 30);
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 99);
        assert(cache.get(3).value() == 30);
    }

    // --- Test 4: Erase ---
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2) == true);
        assert(cache.size() == 2);
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
        // Erase non-existent key
        assert(cache.erase(99) == false);
        // After erase, insertion shouldn't evict if space available
        cache.put(4, 40);
        assert(cache.size() == 3);
        assert(cache.get(1).value() == 10);
    }

    // --- Test 5: Capacity 1 edge case ---
    {
        LRUCache<int, int> cache(1);
        cache.put(1, 10);
        assert(cache.get(1).value() == 10);
        cache.put(2, 20);
        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == 20);
        assert(cache.size() == 1);
    }

    // --- Test 6: String keys/values ---
    {
        LRUCache<std::string, std::string> cache(2);
        cache.put("hello", "world");
        cache.put("foo", "bar");
        assert(cache.get("hello").value() == "world");
        cache.put("baz", "qux");
        // "hello" was MRU, then we accessed "hello" making it MRU again;
        // actually after put("foo","bar"), "foo" is MRU, "hello" is LRU.
        // Then get("hello") makes "hello" MRU, "foo" is LRU.
        // put("baz") evicts "foo"
        assert(!cache.get("foo").has_value());
        assert(cache.get("hello").value() == "world");
        assert(cache.get("baz").value() == "qux");
    }

    // --- Test 7: Concurrent access from 4 threads ---
    {
        LRUCache<int, std::string> cache(20);
        constexpr int NUM_THREADS = 4;
        constexpr int ITERATIONS = 1000;

        std::vector<std::thread> threads;
        threads.reserve(NUM_THREADS);
        for (int t = 0; t < NUM_THREADS; ++t) {
            threads.emplace_back(worker, std::ref(cache), t, ITERATIONS);
        }
        for (auto& t : threads) {
            t.join();
        }
        // Cache should still be valid and within capacity
        assert(cache.size() <= cache.capacity());
    }

    std::cout << "All tests passed!\n";
    return 0;
}
