#include <cassert>
#include <list>
#include <mutex>
#include <shared_mutex>
#include <thread>
#include <unordered_map>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t cap) : capacity_(cap) {}

    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            list_.erase(it->second);
            list_.push_front({key, value});
            it->second = list_.begin();
            return;
        }
        if (list_.size() >= capacity_) {
            auto& back = list_.back();
            map_.erase(back.first);
            list_.pop_back();
        }
        list_.push_front({key, value});
        map_[key] = list_.begin();
    }

    bool get(const K& key, V& out) {
        std::unique_lock<std::shared_mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.splice(list_.begin(), list_, it->second);
        out = it->second->second;
        return true;
    }

    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lock(mu_);
        return map_.size();
    }

    // Returns keys from MRU to LRU (for testing eviction order)
    std::vector<K> keysMRUtoLRU() const {
        std::shared_lock<std::shared_mutex> lock(mu_);
        std::vector<K> result;
        for (auto& [k, v] : list_) result.push_back(k);
        return result;
    }

private:
    std::size_t capacity_;
    mutable std::shared_mutex mu_;
    std::list<std::pair<K, V>> list_; // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Test 1: basic put/get
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(3, 300);
        int val = 0;
        assert(cache.get(1, val) && val == 100);
        assert(cache.get(2, val) && val == 200);
        assert(cache.get(3, val) && val == 300);
    }

    // Test 2: eviction order (LRU evicted first)
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        // Access 1 to make it MRU, so order becomes: 1(MRU), 3, 2(LRU)
        int val;
        cache.get(1, val);
        // Insert 4, should evict 2 (LRU)
        cache.put(4, 40);
        assert(cache.size() == 3);
        assert(!cache.get(2, val));
        assert(cache.get(1, val) && val == 10);
        assert(cache.get(3, val) && val == 30);
        assert(cache.get(4, val) && val == 40);
    }

    // Test 3: update existing key
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(1, 99); // update
        int val;
        assert(cache.get(1, val) && val == 99);
        assert(cache.size() == 2);
        // Key 1 should now be MRU
        cache.put(3, 30);
        cache.put(4, 40); // should evict 2 (LRU)
        assert(!cache.get(2, val));
        assert(cache.get(1, val) && val == 99);
    }

    // Test 4: erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2));
        assert(cache.size() == 2);
        assert(!cache.get(2, [](int&){}));
        int val;
        assert(!cache.erase(99));
        assert(cache.get(1, val) && val == 10);
        assert(cache.get(3, val) && val == 30);
    }

    // Test 5: eviction when at capacity
    {
        LRUCache<int, std::string> cache(2);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(3, "three"); // evicts 1
        std::string s;
        assert(!cache.get(1, s));
        assert(cache.get(2, s) && s == "two");
        assert(cache.get(3, s) && s == "three");
        cache.get(2, s);       // 2 becomes MRU
        cache.put(4, "four");  // evicts 3
        assert(!cache.get(3, s));
        assert(cache.get(2, s) && s == "two");
        assert(cache.get(4, s) && s == "four");
    }

    // Test 6: concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        constexpr int numThreads = 4;
        constexpr int opsPerThread = 1000;
        std::vector<std::thread> threads;
        for (int t = 0; t < numThreads; ++t) {
            threads.emplace_back([&cache, t]() {
                for (int i = 0; i < opsPerThread; ++i) {
                    int key = (t * opsPerThread + i) % 200;
                    cache.put(key, key * 10);
                    int val;
                    cache.get(key, val);
                    if (i % 10 == 0) {
                        cache.erase(key);
                    }
                }
            });
        }
        for (auto& th : threads) th.join();
        // Cache should still be valid and within capacity
        assert(cache.size() <= 50);
    }

    return 0;
}
