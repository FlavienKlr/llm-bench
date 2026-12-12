#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <thread>
#include <unordered_map>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : cap_(capacity) {}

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
        if (order_.size() >= cap_) {
            auto last = std::prev(order_.end());
            map_.erase(last->first);
            order_.pop_back();
        }
        order_.emplace_front(key, value);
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
    std::size_t cap_;
    mutable std::mutex mtx_;
    std::list<std::pair<K, V>> order_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

void testEvictionOrder() {
    LRUCache<int, int> c(3);
    c.put(1, 10); c.put(2, 20); c.put(3, 30);
    assert(c.get(1).value() == 10); // 1 is now most recent
    c.put(4, 40); // evicts 2 (LRU)
    assert(!c.get(2).has_value());
    assert(c.get(1).value() == 10);
    assert(c.get(3).value() == 30);
    assert(c.get(4).value() == 40);
}

void testUpdateExistingKey() {
    LRUCache<int, int> c(2);
    c.put(1, 10); c.put(2, 20);
    c.put(1, 99);
    assert(c.get(1).value() == 99);
    c.put(3, 30); // evicts 2 (LRU), since 1 was updated
    assert(!c.get(2).has_value());
    assert(c.get(1).value() == 99);
    assert(c.get(3).value() == 30);
}

void testErase() {
    LRUCache<int, int> c(3);
    c.put(1, 10); c.put(2, 20); c.put(3, 30);
    assert(c.erase(2));
    assert(!c.get(2).has_value());
    assert(!c.erase(2)); // already erased
    assert(c.size() == 2);
    c.put(4, 40); // no eviction needed
    assert(c.size() == 3);
}

void testConcurrentAccess() {
    LRUCache<int, int> c(50);
    // Pre-populate
    for (int i = 0; i < 50; ++i) c.put(i, i * 10);

    auto worker = [&c](int id) {
        for (int i = 0; i < 200; ++i) {
            int key = (id * 200 + i) % 100;
            c.put(key, key + id);
            auto val = c.get(key);
            (void)val;
            if (i % 3 == 0) c.erase(key);
        }
    };

    std::thread t1(worker, 1);
    std::thread t2(worker, 2);
    std::thread t3(worker, 3);
    std::thread t4(worker, 4);
    t1.join(); t2.join(); t3.join(); t4.join();
    // If we reach here without crash/deadlock, concurrency test passes
    assert(c.size() <= 50);
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrentAccess();
    return 0;
}
