#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <sstream>
#include <stdexcept>
#include <thread>
#include <unordered_map>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {
        if (capacity == 0)
            throw std::invalid_argument("LRUCache capacity must be > 0");
    }

    // Returns a copy of the value, or std::nullopt if key is absent.
    std::optional<V> get(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end())
            return std::nullopt;
        // Move to front (MRU)
        list_.splice(list_.begin(), list_, it->second.listIt);
        return it->second.value;
    }

    // Insert or update a key-value pair. Evicts LRU entry if over capacity.
    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing value, move to front
            it->second.value = value;
            list_.splice(list_.begin(), list_, it->second.listIt);
            return;
        }
        // Evict if at capacity
        if (map_.size() >= capacity_) {
            auto& back = list_.back();
            map_.erase(back.key);
            list_.pop_back();
        }
        list_.push_front({key, value, list_.begin()});
        map_[key] = {key, value, list_.begin()};
    }

    // Returns true if the key was found and erased.
    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end())
            return false;
        list_.erase(it->second.listIt);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return map_.size();
    }

    std::size_t capacity() const { return capacity_; }

private:
    struct Entry {
        K key;
        V value;
        typename std::list<Entry>::iterator listIt;
    };

    mutable std::shared_mutex mutex_;
    std::list<Entry> list_;
    std::unordered_map<K, Entry> map_;
    std::size_t capacity_;
};

// ─── Unit Tests ───────────────────────────────────────────────────────────────

void testBasicGetPut() {
    LRUCache<int, std::string> cache(3);
    assert(cache.get(1) == std::nullopt);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");
    assert(cache.get(1).value() == "one");
    assert(cache.get(2).value() == "two");
    assert(cache.get(3).value() == "three");
    assert(cache.size() == 3);
}

void testEvictionOrder() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    // Access key 1 to make it recently used, so key 2 becomes LRU
    assert(cache.get(1).has_value());
    // Insert 4 → evicts key 2 (LRU)
    cache.put(4, 40);
    assert(cache.get(2) == std::nullopt);
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
}

void testEvictionOnOverwrite() {
    LRUCache<int, int> cache(2);
    cache.put(1, 100);
    cache.put(2, 200);
    // Overwrite key 1, then insert 3 → evicts key 2
    cache.put(1, 999);
    cache.put(3, 300);
    assert(cache.get(1).value() == 999);
    assert(cache.get(2) == std::nullopt);
    assert(cache.get(3).value() == 300);
}

void testErase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.erase(2) == true);
    assert(cache.get(2) == std::nullopt);
    assert(cache.erase(2) == false);
    assert(cache.size() == 2);
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
}

void testConcurrentAccess() {
    LRUCache<int, int> cache(50);
    constexpr int numThreads = 4;
    constexpr int numOps = 5000;

    // Pre-fill
    for (int i = 0; i < 50; ++i)
        cache.put(i, i * 10);

    std::vector<std::thread> threads;
    for (int t = 0; t < numThreads; ++t) {
        threads.emplace_back([&cache, t]() {
            for (int i = 0; i < numOps; ++i) {
                int key = (t * numOps + i) % 200;
                cache.put(key, key + t);
                cache.get(key);
                if (i % 7 == 0)
                    cache.erase(key);
            }
        });
    }
    for (auto& th : threads)
        th.join();

    // After concurrent ops, cache should still be consistent
    assert(cache.size() <= 50);
}

int main() {
    testBasicGetPut();
    testEvictionOrder();
    testEvictionOnOverwrite();
    testErase();
    testConcurrentAccess();

    // Exception test
    bool caught = false;
    try { LRUCache<int, int> bad(0); } catch (const std::invalid_argument&) { caught = true; }
    assert(caught);

    std::ostringstream msg;
    msg << "All LRU cache tests passed.";
    std::puts(msg.str().c_str());
    return 0;
}
