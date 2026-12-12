#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <unordered_map>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        return it->second.value;
    }

    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            list_.erase(it->second.listIt);
            ++counter_;
            it->second.listIt = list_.begin();
            it->second.listIt->second = {key, value, counter_};
            list_.insert(list_.begin(), std::move(it->second));
            list_.erase(list_.begin() + 1);
            map_[key] = std::next(list_.begin())->second;
            return;
        }
        if (map_.size() >= capacity_ && capacity_ > 0) {
            auto& back = list_.back();
            map_.erase(back.first);
            list_.pop_back();
        }
        ++counter_;
        list_.push_front({key, {key, value, counter_}});
        map_[key] = list_.front().second;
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
        K key;
        V value;
        std::uint64_t counter;
    };

    struct ListVal {
        K key;
        V value;
        std::uint64_t counter;
        auto operator<=>(const ListVal& o) const { return counter <=> o.counter; }
    };

    std::size_t capacity_;
    std::uint64_t counter_ = 0;
    std::list<std::pair<K, ListVal>> list_;  // pairs with LRU list node tracking
    std::unordered_map<K, ListVal> map_;
    mutable std::shared_mutex mutex_;
};

// Simplified version using a cleaner approach
template <typename K, typename V>
class SimpleLRUCache {
public:
    explicit SimpleLRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        return it->second->second;
    }

    void getAndUpdate(const K& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return;
        list_.splice(list_.begin(), list_, it->second);
    }

    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        if (map_.size() >= capacity_ && capacity_ > 0) {
            map_.erase(list_.back().second);
            list_.pop_back();
        }
        list_.emplace_front(key, value);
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
    std::list<std::pair<K, V>> list_;  // front = MRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
    mutable std::shared_mutex mutex_;
};

void test_eviction_order() {
    SimpleLRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.get(1).value() == 10);
    cache.put(4, 40);  // evicts 2 (LRU after 1 was accessed)
    assert(cache.get(2) == std::nullopt);
    assert(cache.get(1).value() == 10);
    assert(cache.get(3).value() == 30);
    assert(cache.get(4).value() == 40);
}

void test_update_existing_key() {
    SimpleLRUCache<int, std::string> cache(2);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(1, "updated");
    assert(cache.get(1).value() == "updated");
    cache.put(3, "three");  // evicts 2 (LRU)
    assert(cache.get(1).value() == "updated");
    assert(cache.get(2) == std::nullopt);
}

void test_erase() {
    SimpleLRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.erase(2) == true);
    assert(cache.get(2) == std::nullopt);
    assert(cache.size() == 2);
    assert(cache.erase(99) == false);
    cache.put(4, 40);
    assert(cache.size() == 3);
    cache.put(5, 50);  // evicts 1 (LRU)
    assert(cache.get(1) == std::nullopt);
}

void test_concurrent_access() {
    SimpleLRUCache<int, int> cache(100);
    constexpr int numThreads = 4;
    constexpr int numOps = 500;
    std::thread threads[numThreads];
    for (int t = 0; t < numThreads; ++t) {
        threads[t] = std::thread([&cache, t]() {
            for (int i = 0; i < numOps; ++i) {
                int key = (t * numOps + i) % 200;
                cache.put(key, key * 10);
                cache.get(key);
                if (i % 5 == 0) cache.erase(key + 1);
            }
        });
    }
    for (auto& th : threads) th.join();
    assert(cache.size() <= 100);
}

int main() {
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_concurrent_access();
    return 0;
}
