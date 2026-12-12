#include <cassert>
#include <atomic>
#include <list>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename K, typename V, std::size_t Capacity>
class LRUCache {
public:
    static_assert(Capacity > 0, "capacity must be positive");

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        list_.splice(list_.begin(), list_, it->second); // mark most-recently used
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {              // update existing key
            it->second->second = value;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        if (list_.size() == Capacity) {      // evict least-recently used (back)
            map_.erase(list_.back().first);
            list_.pop_back();
        }
        list_.emplace_front(key, value);
        map_[key] = list_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mu_);
        return map_.size();
    }

private:
    mutable std::mutex mu_;
    std::list<std::pair<K, V>> list_; // front = most recent, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

void testEvictionOrder() {
    LRUCache<int, int, 3> c;
    c.put(1, 100); c.put(2, 200); c.put(3, 300);
    assert(c.get(1).value() == 100); // 1 becomes MRU; LRU order now 2,3,1
    c.put(4, 400);                   // must evict key 2
    assert(!c.get(2).has_value());
    assert(c.get(3).value() == 300);
    assert(c.get(4).value() == 400);
    assert(c.get(1).value() == 100);
    assert(c.size() == 3);
}

void testUpdateExisting() {
    LRUCache<std::string, int, 2> c;
    c.put("a", 1);
    c.put("b", 2);
    c.put("a", 10);                  // update in place, refresh recency
    assert(c.get("a").value() == 10);
    assert(c.size() == 2);           // no growth, no eviction
    c.put("c", 3);                   // "b" is now LRU -> evicted
    assert(!c.get("b").has_value());
    assert(c.get("a").value() == 10);
    assert(c.get("c").value() == 3);
}

void testErase() {
    LRUCache<int, int, 4> c;
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    assert(c.erase(2));
    assert(!c.get(2).has_value());
    assert(!c.erase(2));             // double erase returns false
    assert(c.size() == 2);
    assert(c.get(1).value() == 1);
    assert(c.get(3).value() == 3);
}

void testConcurrentAccess() {
    constexpr std::size_t kCapacity = 50;
    LRUCache<int, int, kCapacity> c;
    std::atomic<long> ops{0};
    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t) {
        threads.emplace_back([&c, &ops, t] {
            for (int i = 0; i < 5000; ++i) {
                int key = (t * 100003 + i * 7) % 100;
                switch (i % 3) {
                    case 0:  c.put(key, i);   break;
                    case 1:  c.get(key);      break;
                    default: c.erase(key);    break;
                }
                ops.fetch_add(1, std::memory_order_relaxed);
            }
        });
    }
    for (auto& th : threads) th.join();
    assert(c.size() <= kCapacity);   // invariant: never exceeds capacity
    assert(ops.load() == 20000);
}

int main() {
    testEvictionOrder();
    testUpdateExisting();
    testErase();
    testConcurrentAccess();
    return 0;
}
