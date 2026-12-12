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
        std::unique_lock<std::shared_mutex> lk(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            items_.erase(it->second);
            map_.erase(it);
        }
        if (items_.size() >= capacity_) {
            auto& back = items_.back();
            map_.erase(back.first);
            items_.pop_back();
        }
        items_.push_front({key, value});
        map_[key] = items_.begin();
    }

    bool get(const K& key, V& out) {
        std::unique_lock<std::shared_mutex> lk(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.splice(items_.begin(), items_, it->second);
        out = it->second->second;
        return true;
    }

    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lk(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() {
        std::shared_lock<std::shared_mutex> lk(mu_);
        return map_.size();
    }

private:
    std::size_t capacity_;
    std::shared_mutex mu_;
    std::list<std::pair<K, V>> items_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // Test basic put/get
    {
        LRUCache<int, int> c(3);
        c.put(1, 100);
        c.put(2, 200);
        c.put(3, 300);
        int v = 0;
        assert(c.get(1, v) && v == 100);
        assert(c.get(2, v) && v == 200);
        assert(c.get(3, v) && v == 300);
        assert(!c.get(4, v));
    }

    // Test eviction order (LRU evicts least recently used)
    {
        LRUCache<int, int> c(3);
        c.put(1, 10); c.put(2, 20); c.put(3, 30);
        // Access 1 to make it recently used, then add 4 evicts 2
        int v;
        c.get(1, v);
        c.put(4, 40);
        assert(!c.get(2, v));
        assert(c.get(1, v) && v == 10);
        assert(c.get(3, v) && v == 30);
        assert(c.get(4, v) && v == 40);
    }

    // Test update of existing key
    {
        LRUCache<int, int> c(2);
        c.put(1, 10);
        c.put(1, 20);
        assert(c.size() == 1);
        int v;
        assert(c.get(1, v) && v == 20);
    }

    // Test erase
    {
        LRUCache<int, int> c(3);
        c.put(1, 10); c.put(2, 20);
        assert(c.erase(1));
        assert(!c.erase(1));
        int v;
        assert(!c.get(1, v));
        assert(c.get(2, v) && v == 20);
        assert(c.size() == 1);
    }

    // Test concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        constexpr int num_threads = 4;
        constexpr int ops_per_thread = 1000;
        std::thread threads[num_threads];
        for (int t = 0; t < num_threads; ++t) {
            threads[t] = std::thread([&cache, t]() {
                for (int i = 0; i < ops_per_thread; ++i) {
                    int key = (t * 100 + i) % 80;
                    cache.put(key, key * 10);
                    int v;
                    cache.get(key, v);
                    if (i % 7 == 0) cache.erase(key);
                }
            });
        }
        for (auto& th : threads) th.join();
        // Just verify no crash and size is valid
        assert(cache.size() <= 50);
    }

    return 0;
}
