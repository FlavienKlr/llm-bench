#include <list>
#include <unordered_map>
#include <optional>
#include <shared_mutex>
#include <cassert>
#include <thread>
#include <string>
#include <vector>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Need unique lock for modifying list order
        lock.unlock();
        std::unique_lock<std::shared_mutex> ulock(mutex_);
        // Re-check after acquiring write lock (another thread may have evicted)
        it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        list_.splice(list_.begin(), list_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing value, move to front
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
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

    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return map_.size();
    }

private:
    std::size_t capacity_;
    std::shared_mutex mutex_;
    std::list<std::pair<K, V>> list_; // front = most recently used
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

void test_eviction_order() {
    LRUCache<int, std::string> cache(3);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");
    // Eviction order: 1 is LRU
    cache.get(1); // 1 becomes most recent, 2 is now LRU
    cache.put(4, "four"); // evicts 2
    assert(!cache.get(2).has_value());
    assert(cache.get(1).has_value());
    assert(cache.get(3).has_value());
    assert(cache.get(4).has_value());
    assert(cache.size() == 3);
}

void test_update_existing_key() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(1, 100); // update
    assert(cache.get(1).value() == 100);
    assert(cache.size() == 2);
    // 2 is now LRU
    cache.put(3, 30);
    cache.put(4, 40); // evicts 2
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 100);
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    assert(cache.erase(1) == true);
    assert(!cache.get(1).has_value());
    assert(cache.size() == 1);
    assert(cache.erase(99) == false);
    cache.put(3, 30);
    cache.put(4, 40); // should not evict anything since size=2 < 3
    assert(cache.size() == 3);
}

void test_concurrent_access() {
    LRUCache<int, int> cache(50);
    constexpr int num_threads = 4;
    constexpr int ops_per_thread = 500;

    std::vector<std::thread> threads;
    for (int t = 0; t < num_threads; ++t) {
        threads.emplace_back([&cache, t]() {
            for (int i = 0; i < ops_per_thread; ++i) {
                int key = (t * 100 + i) % 80;
                if (i % 3 == 0) {
                    cache.put(key, t * 1000 + i);
                } else if (i % 3 == 1) {
                    cache.get(key);
                } else {
                    cache.erase(key);
                }
            }
        });
    }
    for (auto& th : threads) th.join();
    assert(cache.size() <= 50);
}

int main() {
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_concurrent_access();
    return 0;
}
