#include <list>
#include <vector>
#include <unordered_map>
#include <optional>
#include <mutex>
#include <cassert>
#include <string>
#include <thread>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t cap) : capacity_(cap) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& val) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = val;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (order_.size() >= capacity_) {
            auto& back = order_.back();
            map_.erase(back.first);
            order_.pop_back();
        }
        order_.push_front({key, val});
        map_[key] = order_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() {
        std::lock_guard<std::mutex> lock(mtx_);
        return map_.size();
    }

private:
    using ListIter = typename std::list<std::pair<K, V>>::iterator;
    std::size_t capacity_;
    std::list<std::pair<K, V>> order_;
    std::unordered_map<K, ListIter> map_;
    mutable std::mutex mtx_;
};

int main() {
    // Test basic put/get
    {
        LRUCache<int, std::string> cache(3);
        cache.put(1, "one");
        cache.put(2, "two");
        cache.put(3, "three");
        assert(cache.get(1).value() == "one");
        assert(cache.get(2).value() == "two");
        assert(cache.get(3).value() == "three");
        assert(cache.size() == 3);
    }

    // Test eviction order: accessing 1 makes 2 the LRU
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        cache.get(1); // 1 is now MRU, 2 is LRU
        cache.put(4, 40); // evicts 2
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
        assert(cache.get(4).value() == 40);
    }

    // Test eviction when key updated (update doesn't evict)
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(1, 100); // update existing
        assert(cache.size() == 2);
        assert(cache.get(1).value() == 100);
        assert(cache.get(2).value() == 20);
    }

    // Test eviction on put after update makes key MRU
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(1, 99); // 1 is MRU now, 2 is LRU
        cache.put(3, 30); // evicts 2
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 99);
        assert(cache.get(3).value() == 30);
    }

    // Test erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2));
        assert(!cache.get(2).has_value());
        assert(!cache.erase(2)); // already erased
        assert(cache.size() == 2);
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
    }

    // Test capacity=1
    {
        LRUCache<int, int> cache(1);
        cache.put(1, 10);
        assert(cache.get(1).value() == 10);
        cache.put(2, 20);
        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == 20);
    }

    // Test missing key
    {
        LRUCache<std::string, int> cache(5);
        assert(!cache.get("noexist").has_value());
        assert(!cache.erase("noexist"));
    }

    // Concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        // Pre-populate
        for (int i = 0; i < 50; ++i) cache.put(i, i);

        std::vector<std::thread> threads;
        for (int t = 0; t < 4; ++t) {
            threads.emplace_back([&cache, t]() {
                for (int i = 0; i < 200; ++i) {
                    int key = (t * 200 + i) % 100;
                    cache.put(key, key * 2);
                    auto val = cache.get(key);
                    (void)val;
                    if (i % 10 == 0) {
                        cache.erase(key);
                    }
                }
            });
        }
        for (auto& th : threads) th.join();

        // Cache should still be consistent (size <= capacity)
        assert(cache.size() <= 50);
    }

    // Concurrent mixed operations stress test
    {
        LRUCache<int, int> cache(10);
        std::vector<std::thread> threads;
        for (int t = 0; t < 4; ++t) {
            threads.emplace_back([&cache, t]() {
                for (int i = 0; i < 500; ++i) {
                    int key = i % 20;
                    switch (i % 3) {
                        case 0: cache.put(key, key + t); break;
                        case 1: cache.get(key); break;
                        case 2: cache.erase(key); break;
                    }
                }
            });
        }
        for (auto& th : threads) th.join();
        assert(cache.size() <= 10);
    }

    return 0;
}
