#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <cassert>
#include <thread>
#include <string>
#include <iostream>

template<typename K, typename V>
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

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (order_.size() >= capacity_) {
            auto last = order_.back();
            map_.erase(last.first);
            order_.pop_back();
        }
        order_.push_front({key, value});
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

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mtx_);
        return map_.size();
    }

private:
    std::size_t capacity_;
    mutable std::mutex mtx_;
    std::list<std::pair<K, V>> order_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

void testEvictionOrder() {
    LRUCache<int, std::string> cache(3);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");
    assert(cache.get(1).value() == "one");
    cache.put(4, "four"); // evicts 2 (LRU after 1 was accessed)
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == "one");
    assert(cache.get(3).value() == "three");
    assert(cache.get(4).value() == "four");
    std::cout << "  testEvictionOrder passed\n";
}

void testUpdateExisting() {
    LRUCache<int, int> cache(2);
    cache.put(1, 100);
    cache.put(2, 200);
    cache.put(1, 999); // update, makes 1 most recent
    cache.put(3, 300); // evicts 2
    assert(cache.get(1).value() == 999);
    assert(!cache.get(2).has_value());
    assert(cache.get(3).value() == 300);
    std::cout << "  testUpdateExisting passed\n";
}

void testErase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.size() == 3);
    assert(cache.erase(2) == true);
    assert(cache.size() == 2);
    assert(!cache.get(2).has_value());
    assert(cache.erase(2) == false);
    cache.put(4, 40); // should not evict since size < capacity
    assert(cache.size() == 3);
    assert(cache.get(1).has_value());
    std::cout << "  testErase passed\n";
}

void testConcurrency() {
    LRUCache<int, int> cache(50);
    constexpr int numThreads = 4;
    constexpr int opsPerThread = 500;

    std::thread threads[numThreads];
    for (int t = 0; t < numThreads; ++t) {
        threads[t] = std::thread([&cache, t]() {
            for (int i = 0; i < opsPerThread; ++i) {
                int key = (t * opsPerThread + i) % 80;
                if (i % 4 == 0) {
                    cache.erase(key);
                } else if (i % 4 == 1) {
                    cache.get(key);
                } else {
                    cache.put(key, i);
                }
            }
        });
    }
    for (auto& th : threads) th.join();
    assert(cache.size() <= 50);
    std::cout << "  testConcurrency passed\n";
}

int main() {
    std::cout << "Running LRU Cache tests:\n";
    testEvictionOrder();
    testUpdateExisting();
    testErase();
    testConcurrency();
    std::cout << "All tests passed!\n";
    return 0;
}
