#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <optional>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename K, typename V>
class LruCache {
public:
    explicit LruCache(std::size_t capacity) : cap_(capacity) {}

    void put(const K& k, const V& v) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(k);
        if (it != map_.end()) {
            it->second->second = v;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        list_.emplace_front(k, v);
        map_[k] = list_.begin();
        if (list_.size() > cap_) {
            map_.erase(list_.back().first);
            list_.pop_back();
        }
    }

    std::optional<V> get(const K& k) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(k);
        if (it == map_.end()) return std::nullopt;
        list_.splice(list_.begin(), list_, it->second);
        return it->second->second;
    }

    bool erase(const K& k) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(k);
        if (it == map_.end()) return false;
        list_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mtx_);
        return list_.size();
    }

private:
    std::size_t cap_;
    mutable std::mutex mtx_;
    std::list<std::pair<K, V>> list_;  // front = most recently used
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

void testEvictionOrder() {
    LruCache<int, std::string> c(2);
    c.put(1, "a");
    c.put(2, "b");
    assert(c.get(1).value() == "a");  // 1 becomes MRU, 2 is now LRU
    c.put(3, "c");                    // evicts 2
    assert(!c.get(2).has_value());
    assert(c.get(1).value() == "a");
    assert(c.get(3).value() == "c");
    c.put(4, "d");                    // 1 was refreshed but 3 is MRU -> evict 1
    assert(!c.get(1).has_value());
    assert(c.size() == 2);
}

void testUpdateExistingKey() {
    LruCache<int, int> c(3);
    c.put(7, 100);
    c.put(7, 200);  // update, not insert
    assert(c.size() == 1);
    assert(c.get(7).value() == 200);
    assert(c.size() == 1);
}

void testErase() {
    LruCache<int, int> c(2);
    c.put(1, 1);
    c.put(2, 2);
    assert(!c.erase(99));       // missing key
    assert(c.erase(1));
    assert(!c.get(1).has_value());
    assert(c.size() == 1);
    c.put(1, 10);               // slot reusable after erase
    assert(c.get(1).value() == 10);
    assert(c.size() == 2);
}

void testConcurrent() {
    LruCache<int, int> c(50);
    auto worker = [&c](int id) {
        for (int i = 0; i < 2000; ++i) {
            int k = (id * 13 + i) % 200;
            if (i % 3 == 0) c.put(k, k * id);
            else if (i % 3 == 1) c.get(k);
            else c.erase(k);
        }
    };
    std::vector<std::thread> ts;
    for (int t = 0; t < 4; ++t) ts.emplace_back(worker, t);
    for (auto& th : ts) th.join();
    assert(c.size() <= 50);
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrent();
    return 0;
}
