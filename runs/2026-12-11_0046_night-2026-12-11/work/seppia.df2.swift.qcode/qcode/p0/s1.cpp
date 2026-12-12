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
    explicit LRUCache(std::size_t cap) : cap_{cap} {}

    std::optional<V> get(const K& key) {
        std::shared_lock<std::shared_mutex> lock{mtx_};
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Need unique lock for LRU reorder
        lock.unlock();
        std::unique_lock<std::shared_mutex> ulock{mtx_};
        items_.splice(items_.begin(), items_, it->second.nodeIt);
        return it->second.value;
    }

    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock{mtx_};
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second.value = value;
            items_.splice(items_.begin(), items_, it->second.nodeIt);
            return;
        }
        if (items_.size() == cap_) {
            auto last = std::prev(items_.end());
            map_.erase(last->first);
            items_.pop_back();
        }
        items_.push_front({key, value});
        map_[key] = Entry{value, items_.begin()};
    }

    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lock{mtx_};
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second.nodeIt);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lock{mtx_};
        return map_.size();
    }

private:
    struct Entry {
        V value;
        typename std::list<std::pair<K, V>>::iterator nodeIt;
    };
    std::size_t cap_;
    mutable std::shared_mutex mtx_;
    std::list<std::pair<K, V>> items_; // front = MRU
    std::unordered_map<K, Entry> map_;
};

int main() {
    // Eviction order
    {
        LRUCache<int, std::string> cache(2);
        cache.put(1, "a");
        cache.put(2, "b");
        assert(cache.get(1).value() == "a"); // 1 is now MRU
        cache.put(3, "c"); // evicts 2
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == "a");
        assert(cache.get(3).value() == "c");
        assert(cache.size() == 2);
    }
    // Update existing key
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(1, 100); // update
        assert(cache.get(1).value() == 100);
        assert(cache.size() == 2);
        cache.put(3, 30);
        cache.put(4, 40); // evicts 2 (LRU)
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 100);
    }
    // Erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 1);
        cache.put(2, 2);
        assert(cache.erase(1));
        assert(!cache.erase(1)); // already erased
        assert(cache.size() == 1);
        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == 2);
    }
    // Concurrent access from 4 threads
    {
        LRUCache<int, int> cache(100);
        for (int i = 0; i < 100; ++i) cache.put(i, i);
        std::thread threads[4];
        for (int t = 0; t < 4; ++t) {
            threads[t] = std::thread([&cache, t]() {
                for (int i = 0; i < 200; ++i) {
                    int key = (t * 200 + i) % 150;
                    cache.put(key, key * 2);
                    cache.get(key);
                    if (i % 3 == 0) cache.erase(key);
                }
            });
        }
        for (auto& th : threads) th.join();
    }
    return 0;
}
