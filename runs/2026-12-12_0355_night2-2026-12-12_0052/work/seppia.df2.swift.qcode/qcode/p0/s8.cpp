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
    std::size_t capacity;
    std::list<K> order; // front = MRU, back = LRU
    std::unordered_map<K, std::pair<V, typename std::list<K>::iterator>> map;
    mutable std::shared_mutex mtx;

public:
    explicit LRUCache(std::size_t cap) : capacity(cap) { assert(cap > 0); }

    void put(const K& key, const V& val) {
        std::unique_lock lock(mtx);
        auto it = map.find(key);
        if (it != map.end()) {
            it->second.first = val;
            order.erase(it->second.second);
            order.push_front(key);
            it->second.second = order.begin();
            return;
        }
        if (map.size() >= capacity) {
            map.erase(order.back());
            order.pop_back();
        }
        order.push_front(key);
        map[key] = {val, order.begin()};
    }

    std::optional<V> get(const K& key) const {
        std::unique_lock lock(mtx);
        auto it = map.find(key);
        if (it == map.end()) return std::nullopt;
        order.erase(it->second.second);
        order.push_front(key);
        it->second.second = order.begin();
        return it->second.first;
    }

    bool erase(const K& key) {
        std::unique_lock lock(mtx);
        auto it = map.find(key);
        if (it == map.end()) return false;
        order.erase(it->second.second);
        map.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock lock(mtx);
        return map.size();
    }
};

void testEviction() {
    LRUCache<int, std::string> c(3);
    c.put(1, "a"); c.put(2, "b"); c.put(3, "c");
    c.get(1);                    // order: 1,3,2
    c.put(4, "d");              // evict 2 -> order: 4,1,3
    assert(!c.get(2).has_value());
    assert(c.get(1).value() == "a");
    assert(c.get(3).value() == "c");
    assert(c.get(4).value() == "d");
    assert(c.size() == 3);
}

void testUpdate() {
    LRUCache<int, int> c(2);
    c.put(1, 10); c.put(2, 20);
    c.put(1, 99);               // update, no eviction
    assert(c.get(1).value() == 99);
    assert(c.size() == 2);
    assert(c.get(2).value() == 20);
}

void testErase() {
    LRUCache<int, int> c(3);
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    assert(c.erase(2));
    assert(!c.get(2).has_value());
    assert(!c.erase(2));       // double erase
    assert(c.size() == 2);
}

void testConcurrent() {
    LRUCache<int, int> c(16);
    constexpr int nThreads = 4, nOps = 5000;
    std::thread threads[nThreads];
    for (int t = 0; t < nThreads; ++t) {
        threads[t] = std::thread([&c, t]() {
            for (int i = 0; i < nOps; ++i) {
                int key = (t * 13 + i) % 64;
                if (i % 3 == 0) c.put(key, i);
                else if (i % 3 == 1) c.get(key);
                else c.erase(key);
            }
        });
    }
    for (auto& th : threads) th.join();
    assert(c.size() <= 16);
}

void testCapacityOne() {
    LRUCache<int, int> c(1);
    c.put(1, 1); c.put(2, 2);
    assert(!c.get(1).has_value());
    assert(c.get(2).value() == 2);
}

int main() {
    testEviction();
    testUpdate();
    testErase();
    testConcurrent();
    testCapacityOne();
    // Basic output
    {
        LRUCache<std::string, int> c(2);
        c.put("x", 1); c.put("y", 2); c.get("x"); c.put("z", 3);
        assert(!c.get("y").has_value());
        assert(c.get("x").value() == 1);
        assert(c.get("z").value() == 3);
    }
    std::ostringstream oss;
    oss << "All tests passed.";
    assert(oss.str() == "All tests passed.");
    return 0;
}
