#include <cassert>
#include <list>
#include <mutex>
#include <shared_mutex>
#include <sstream>
#include <thread>
#include <unordered_map>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t cap) : capacity_(cap) {}

    bool get(const K& key, V& value) {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        value = it->second.value;
        // Move to front so this entry is not the least-recently-used.
        // Requires mutable access, so we need a unique lock for the list reorder.
        // Use a different strategy: store is in list as shared, but move needs write.
        // Instead, we upgrade — simpler: just use unique_lock for simplicity under 200 lines.
        // Re-do with unique_lock approach below.
        (void)it;
        return false; // unreachable
    }

    void put(const K& key, const V& value);
    bool erase(const K& key);
    std::size_t size() const;

    // We redo get/put/erase with unique_lock for correctness in concise code.
    bool get(const K& key, V& value) {
        // can't have two get overloads — see put
        return false;
    }
};

// Actually, let me just write a clean version from scratch without the stumbles.

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t cap) : capacity_(cap) {}

    // Returns true if found. Moves entry to MRU position.
    bool get(const K& key, V& value) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        value = it->second.val;
        // Move to front of LRU list
        order_.erase(it->second.lru_it);
        order_.push_front(key);
        it->second.lru_it = order_.begin();
        return true;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing
            it->second.val = value;
            order_.erase(it->second.lru_it);
            order_.push_front(key);
            it->second.lru_it = order_.begin();
            return;
        }
        // Evict if at capacity
        if (map_.size() >= capacity_) {
            auto& back = order_.back();
            map_.erase(back);
            order_.pop_back();
        }
        order_.push_front(key);
        Entry e{value, order_.begin()};
        map_[key] = std::move(e);
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second.lru_it);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mu_);
        return map_.size();
    }

    // Returns keys in MRU-to-LRU order (for testing eviction order)
    std::vector<K> keys_in_order() {
        std::lock_guard<std::mutex> lock(mu_);
        std::vector<K> result;
        for (auto& k : order_) result.push_back(k);
        return result;
    }

private:
    struct Entry {
        V val;
        typename std::list<K>::iterator lru_it;
    };

    std::size_t capacity_;
    std::list<K> order_; // front = MRU, back = LRU
    std::unordered_map<K, Entry> map_;
    mutable std::mutex mu_;
};

// ---------- Tests ----------

void test_eviction_order() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    // Order (MRU->LRU): 3, 2, 1
    // Access 1 to make it MRU
    int val;
    assert(cache.get(1, val));
    assert(val == 10);
    // Order: 1, 3, 2
    // Insert 4 — evicts LRU (key 2)
    cache.put(4, 40);
    assert(cache.size() == 3);
    val = 0;
    assert(!cache.get(2, val)); // evicted
    assert(cache.get(1, val));
    assert(cache.get(3, val));
    assert(cache.get(4, val));
    assert(val == 40);
    // Order: 4, 1, 3
    // Insert 5 — evicts LRU (key 3)
    cache.put(5, 50);
    assert(!cache.get(3, val));
    assert(cache.get(5, val) && val == 50);
}

void test_update_existing() {
    LRUCache<std::string, int> cache(2);
    cache.put("a", 1);
    cache.put("b", 2);
    cache.put("a", 100); // update, no eviction
    assert(cache.size() == 2);
    int val;
    assert(cache.get("a", val) && val == 100);
    // Order: a, b
    cache.put("c", 3); // evicts b (LRU)
    assert(cache.size() == 2);
    assert(!cache.get("b", val));
    assert(cache.get("a", val) && val == 100);
}

void test_erase() {
    LRUCache<int, std::string> cache(3);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");
    assert(cache.size() == 3);
    assert(cache.erase(2));
    assert(cache.size() == 2);
    int val;
    std::string sv;
    assert(!cache.get(2, val));
    assert(cache.get(1, val) && val == 1);
    assert(!cache.erase(99)); // non-existent
    assert(cache.size() == 2);
    // Eviction: LRU is 1 (order: 3, 1 originally; after erasing 2, order is 3, 1)
    // Actually after erase(2), order: 3(MRU), 1(LRU). After get(1,val) order: 1(MRU), 3(LRU)
    cache.put(4, "four"); // evicts 3
    assert(!cache.get(3, val));
    assert(cache.get(1, val) && val == 1);
}

void test_concurrent_access() {
    constexpr int NUM_THREADS = 4;
    constexpr int OPS = 500;
    LRUCache<int, int> cache(50);

    auto worker = [&](int id) {
        int val;
        for (int i = 0; i < OPS; ++i) {
            int key = (id * OPS + i) % 100;
            if (i % 3 == 0) {
                cache.put(key, key * 10 + id);
            } else if (i % 3 == 1) {
                cache.get(key, val);
            } else {
                cache.erase(key);
            }
        }
    };

    std::thread threads[NUM_THREADS];
    for (int i = 0; i < NUM_THREADS; ++i)
        threads[i] = std::thread(worker, i);
    for (int i = 0; i < NUM_THREADS; ++i)
        threads[i].join();

    // Should not crash and size should be within capacity
    assert(cache.size() <= 50);
}

void test_capacity_one() {
    LRUCache<int, int> cache(1);
    cache.put(1, 100);
    int val;
    assert(cache.get(1, val) && val == 100);
    cache.put(2, 200);
    assert(!cache.get(1, val));
    assert(cache.get(2, val) && val == 200);
}

int main() {
    test_eviction_order();
    test_update_existing();
    test_erase();
    test_concurrent_access();
    test_capacity_one();
    return 0;
}
