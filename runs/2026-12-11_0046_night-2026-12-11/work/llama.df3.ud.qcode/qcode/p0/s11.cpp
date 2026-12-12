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
    explicit LRUCache(std::size_t cap) : capacity_(cap) {}

    std::optional<V> get(const K& key) {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Need exclusive lock to move item in list
        lock.unlock();
        std::unique_lock<std::shared_mutex> wlock(mutex_);
        list_.splice(list_.begin(), list_, it->second.listIt);
        return it->second.value;
    }

    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second.value = value;
            list_.splice(list_.begin(), list_, it->second.listIt);
            return;
        }
        if (map_.size() >= capacity_) {
            auto& back = list_.back();
            map_.erase(back.key);
            list_.pop_back();
        }
        list_.push_front({key, value});
        map_[key] = {list_.begin(), value};
    }

    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second.listIt);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return map_.size();
    }

private:
    struct Entry {
        typename std::list<std::pair<K, V>>::iterator listIt;
        V value;
    };
    std::size_t capacity_;
    mutable std::shared_mutex mutex_;
    std::list<std::pair<K, V>> list_;  // front = MRU
    std::unordered_map<K, Entry> map_;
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

    // Test eviction order (LRU evicted)
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        // Access 1 to make 2 the LRU
        cache.get(1);
        cache.put(4, 40);  // should evict 2
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
        assert(cache.get(4).value() == 40);
    }

    // Test update of existing key
    {
        LRUCache<int, int> cache(2);
        cache.put(1, 100);
        cache.put(2, 200);
        cache.put(1, 999);  // update, moves 1 to MRU, 2 becomes LRU
        assert(cache.get(1).value() == 999);
        cache.put(3, 300);  // evicts 2
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 999);
        assert(cache.get(3).value() == 300);
    }

    // Test erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.erase(2));
        assert(!cache.get(2).has_value());
        assert(cache.size() == 2);
        assert(!cache.erase(99));
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
    }

    // Test concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        constexpr int numThreads = 4;
        constexpr int opsPerThread = 1000;
        std::thread threads[numThreads];

        for (int t = 0; t < numThreads; ++t) {
            threads[t] = std::thread([&cache, t]() {
                for (int i = 0; i < opsPerThread; ++i) {
                    int key = (t * opsPerThread + i) % 100;
                    cache.put(key, key * 10);
                    auto val = cache.get(key);
                    if (val.has_value()) {
                        assert(val.value() == key * 10);
                    }
                    if (i % 5 == 0) {
                        cache.erase(key + 50);
                    }
                }
            });
        }
        for (auto& th : threads) th.join();
        // Final consistency check: size never exceeds capacity
        assert(cache.size() <= 50);
    }

    return 0;
}
