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
    explicit LRUCache(std::size_t cap) : capacity_(cap) {}

    std::optional<V> get(const K& key) {
        std::shared_lock<std::shared_mutex> lk(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        lk.unlock();
        std::unique_lock<std::shared_mutex> ulk(mtx_);
        list_.splice(list_.begin(), list_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& val) {
        std::unique_lock<std::shared_mutex> lk(mtx_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = val;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        if (list_.size() >= capacity_) {
            auto last = std::prev(list_.end());
            map_.erase(last->first);
            list_.pop_back();
        }
        list_.push_front({key, val});
        map_[key] = list_.begin();
    }

    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lk(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lk(mtx_);
        return map_.size();
    }

private:
    std::size_t capacity_;
    mutable std::shared_mutex mtx_;
    std::list<std::pair<K, V>> list_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

// ---------------------------------------------------------------------------
// Unit tests
// ---------------------------------------------------------------------------

static void test_basic_get_put() {
    LRUCache<int, std::string> cache(3);
    assert(!cache.get(1).has_value());
    cache.put(1, "one");
    assert(cache.get(1).value() == "one");
    assert(cache.size() == 1);
}

static void test_eviction_order() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    // Access 1 so 2 becomes LRU
    cache.get(1);
    cache.put(4, 40); // evicts key 2
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
    assert(cache.size() == 3);
}

static void test_update_existing_key() {
    LRUCache<int, int> cache(2);
    cache.put(1, 100);
    cache.put(2, 200);
    cache.put(1, 999); // update, should not evict
    assert(cache.get(1).value() == 999);
    assert(cache.get(2).value() == 200);
    assert(cache.size() == 2);
}

static void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 1);
    cache.put(2, 2);
    cache.put(3, 3);
    assert(cache.erase(2));
    assert(!cache.get(2).has_value());
    assert(!cache.erase(99));
    assert(cache.size() == 2);
}

static void test_concurrent_access() {
    LRUCache<int, int> cache(50);
    constexpr int num_threads = 4;
    constexpr int ops_per_thread = 5000;

    std::vector<std::thread> threads;
    threads.reserve(num_threads);

    for (int t = 0; t < num_threads; ++t) {
        threads.emplace_back([&cache, t]() {
            for (int i = 0; i < ops_per_thread; ++i) {
                int key = (t * ops_per_thread + i) % 100;
                cache.put(key, i);
                cache.get(key);
                if (i % 7 == 0) cache.erase(key);
            }
        });
    }
    for (auto& th : threads) th.join();
    // No crash or data-race asserts needed; TSAN would flag issues
    assert(cache.size() <= 50);
}

int main() {
    test_basic_get_put();
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_concurrent_access();
    return 0;
}
