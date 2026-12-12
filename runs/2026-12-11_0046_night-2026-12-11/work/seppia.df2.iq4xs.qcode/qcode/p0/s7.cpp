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
        std::shared_lock<std::shared_mutex> rl(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        std::shared_lock<std::shared_mutex> wl(mu_);
        wl.unlock();
        std::unique_lock<std::shared_mutex> ul(mu_);
        items_.splice(items_.begin(), items_, it->second.sp);
        return it->second.val;
    }

    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> ul(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            items_.erase(it->second.sp);
            map_.erase(it);
        }
        if (map_.size() >= capacity_) {
            auto& back = items_.back();
            map_.erase(back.key);
            items_.pop_back();
        }
        items_.emplace_front(Item{key, value, items_.before_begin()});
        map_[key] = items_.begin();
    }

    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> ul(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second.sp);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> sl(mu_);
        return map_.size();
    }

    bool contains(const K& key) const {
        std::shared_lock<std::shared_mutex> sl(mu_);
        return map_.count(key) > 0;
    }

private:
    struct Item {
        K key;
        V val;
        typename std::list<Item>::iterator sp;
    };
    std::size_t capacity_;
    mutable std::shared_mutex mu_;
    std::list<Item> items_;
    std::unordered_map<K, typename std::list<Item>::iterator> map_;
};

void testEviction() {
    LRUCache<int, int> c(3);
    c.put(1, 10); c.put(2, 20); c.put(3, 30);
    assert(c.get(1).value() == 10);
    c.put(4, 40); // evicts 2 (LRU after 1 was accessed)
    assert(!c.contains(2));
    assert(c.get(1).value() == 10);
    assert(c.get(3).value() == 30);
    assert(c.get(4).value() == 40);
    assert(c.size() == 3);
}

void testUpdate() {
    LRUCache<int, std::string> c(2);
    c.put(1, "a"); c.put(2, "b");
    c.put(1, "z"); // update existing
    assert(c.get(1).value() == "z");
    c.put(3, "c"); // evicts 2 (1 was updated = most recent)
    assert(!c.contains(2));
    assert(c.get(1).value() == "z");
    assert(c.size() == 2);
}

void testErase() {
    LRUCache<int, int> c(3);
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    assert(c.erase(2));
    assert(!c.erase(2));
    assert(!c.contains(2));
    assert(c.get(1).value() == 1);
    assert(c.get(3).value() == 3);
    assert(c.size() == 2);
}

void testConcurrent() {
    LRUCache<int, int> c(50);
    constexpr int numThreads = 4;
    constexpr int opsPerThread = 500;

    std::thread threads[numThreads];
    for (int t = 0; t < numThreads; ++t) {
        threads[t] = std::thread([&c, t]() {
            for (int i = 0; i < opsPerThread; ++i) {
                int key = (t * opsPerThread + i) % 100;
                if (i % 3 == 0) {
                    c.put(key, key * 10 + t);
                } else if (i % 3 == 1) {
                    c.get(key);
                } else {
                    c.erase(key);
                }
            }
        });
    }
    for (auto& th : threads) th.join();
    assert(c.size() <= 50);
}

int main() {
    testEviction();
    testUpdate();
    testErase();
    testConcurrent();
    return 0;
}
