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
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {
        assert(capacity > 0 && "capacity must be positive");
    }

    std::optional<V> get(const K& key) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        list_.splice(list_.begin(), list_, it->second.lru_it);
        return it->second.value;
    }

    void put(const K& key, const V& value) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second.value = value;
            list_.splice(list_.begin(), list_, it->second.lru_it);
            return;
        }
        if (map_.size() >= capacity_) {
            auto& back = list_.back();
            map_.erase(back.first);
            list_.pop_back();
        }
        list_.emplace_front(key, value);
        map_[key] = Entry{value, list_.begin()};
    }

    bool erase(const K& key) {
        std::unique_lock lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second.lru_it);
        map_.erase(it);
        return true;
    }

    bool contains(const K& key) {
        std::shared_lock lock(mutex_);
        return map_.find(key) != map_.end();
    }

    std::size_t size() const {
        std::shared_lock lock(mutex_);
        return map_.size();
    }

private:
    struct Entry {
        V value;
        typename std::list<std::pair<K, V>>::iterator lru_it;
    };
    std::size_t capacity_;
    mutable std::shared_mutex mutex_;
    std::list<std::pair<K, V>> list_;
    std::unordered_map<K, Entry> map_;
};

void test_basic_get_put() {
    LRUCache<int, std::string> cache(2);
    assert(!cache.get(1).has_value());
    cache.put(1, "one");
    assert(cache.get(1).value() == "one");
    cache.put(2, "two");
    assert(cache.get(1).value() == "one");
    assert(cache.get(2).value() == "two");
    assert(cache.size() == 2);
}

void test_eviction_order() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10); cache.put(2, 20); cache.put(3, 30);
    assert(cache.get(1).value() == 10);
    cache.put(4, 40); // evicts 2 (LRU)
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
}

void test_update_existing_key() {
    LRUCache<int, int> cache(2);
    cache.put(1, 100); cache.put(2, 200);
    cache.put(1, 999); // update, moves to front
    assert(cache.get(1).value() == 999);
    assert(cache.size() == 2);
    cache.put(3, 300); // evicts 2
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 999);
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10); cache.put(2, 20); cache.put(3, 30);
    assert(cache.erase(2));
    assert(!cache.contains(2));
    assert(!cache.erase(2)); // already erased
    cache.put(4, 40); // evicts 1 (LRU after erase)
    assert(!cache.get(1).has_value());
    assert(cache.get(3).value() == 30);
}

void test_concurrent_access() {
    constexpr int CAPACITY = 50;
    constexpr int NUM_THREADS = 4;
    constexpr int OPS_PER_THREAD = 2000;
    LRUCache<int, int> cache(CAPACITY);

    for (int i = 0; i < CAPACITY; ++i) cache.put(i, i);

    std::thread workers[NUM_THREADS];
    for (int t = 0; t < NUM_THREADS; ++t) {
        workers[t] = std::thread([&cache, t]() {
            std::srand(static_cast<unsigned>(t));
            for (int i = 0; i < OPS_PER_THREAD; ++i) {
                int key = std::rand() % 200;
                if (i % 3 == 0) {
                    cache.put(key, key * 10 + t);
                } else if (i % 3 == 1) {
                    auto val = cache.get(key);
                    (void)val;
                } else {
                    cache.erase(key);
                }
            }
        });
    }
    for (auto& w : workers) w.join();
    assert(cache.size() <= static_cast<std::size_t>(CAPACITY));
}

void test_capacity_one() {
    LRUCache<int, int> cache(1);
    cache.put(1, 1);
    assert(cache.get(1).value() == 1);
    cache.put(2, 2);
    assert(!cache.get(1).has_value());
    assert(cache.get(2).value() == 2);
}

int main() {
    test_basic_get_put();
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_concurrent_access();
    test_capacity_one();
    return 0;
}
