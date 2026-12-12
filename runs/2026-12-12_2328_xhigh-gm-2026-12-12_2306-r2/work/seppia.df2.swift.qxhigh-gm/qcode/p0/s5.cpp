#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>

template <class K, class V>
class LRUCache {
public:
    explicit LRUCache(std::size_t cap) : cap_(cap) {}

    void put(const K& k, const V& v) {
        std::lock_guard<std::mutex> lk(m_);
        auto it = idx_.find(k);
        if (it != idx_.end()) {                 // update existing key
            it->second->second = v;
            lru_.splice(lru_.begin(), lru_, it->second);
            return;
        }
        if (lru_.size() >= cap_) return;        // capacity 0 stores nothing
        lru_.emplace_front(k, v);
        idx_[k] = lru_.begin();
    }

    bool get(const K& k, V& out) {
        std::lock_guard<std::mutex> lk(m_);
        auto it = idx_.find(k);
        if (it == idx_.end()) return false;
        lru_.splice(lru_.begin(), lru_, it->second); // mark MRU
        out = it->second->second;
        return true;
    }

    bool erase(const K& k) {
        std::lock_guard<std::mutex> lk(m_);
        auto it = idx_.find(k);
        if (it == idx_.end()) return false;
        lru_.erase(it->second);
        idx_.erase(it);
        return true;
    }

    bool contains(const K& k) {
        std::lock_guard<std::mutex> lk(m_);
        return idx_.find(k) != idx_.end();
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lk(m_);
        return idx_.size();
    }

private:
    using ListIt = typename std::list<std::pair<K, V>>::iterator;
    mutable std::mutex m_;
    std::size_t cap_;
    std::list<std::pair<K, V>> lru_;            // front = MRU, back = LRU
    std::unordered_map<K, ListIt> idx_;
};

static void testEvictionOrder() {
    LRUCache<int, int> c(2);
    c.put(1, 11); c.put(2, 22);
    int v = 0;
    assert(c.get(1, v) && v == 11);             // 1 becomes MRU
    c.put(3, 33);                               // evicts LRU key 2
    assert(c.size() == 2);
    assert(!c.contains(2) && c.contains(1) && c.contains(3));
    c.put(4, 44);                               // evicts key 1
    assert(!c.contains(1) && c.contains(3) && c.contains(4));
    LRUCache<int, int> z(0);
    z.put(9, 9);
    assert(z.size() == 0 && !z.contains(9));
}

static void testUpdateExistingKey() {
    LRUCache<std::string, int> c(2);
    c.put("a", 1); c.put("b", 2);
    c.put("a", 100);                            // overwrite
    int v = 0;
    assert(c.get("a", v) && v == 100);
    assert(c.size() == 2);
    c.put("c", 3);                              // "b" is now LRU
    assert(!c.contains("b") && c.contains("a") && c.contains("c"));
}

static void testErase() {
    LRUCache<int, int> c(3);
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    assert(c.erase(2) && !c.erase(2));
    assert(!c.contains(2) && c.size() == 2);
    int v = 0;
    assert(c.get(1, v) && v == 1);
    assert(c.get(3, v) && v == 3);
    c.put(4, 4);                                // evicts 1 (LRU)
    assert(!c.contains(1) && c.contains(3) && c.contains(4));
}

static void testConcurrent() {
    constexpr std::size_t CAP = 64;
    LRUCache<int, int> c(CAP);
    auto worker = [&c](int t) {
        for (int i = 0; i < 500; ++i) {
            int key = (t * 17 + i * 13) % 128;  // overlapping key space
            c.put(key, key);
            int v = -1;
            assert(c.get(key, v) && v == key);  // value is always key
            if (i % 7 == 0) c.erase(key);
            assert(c.size() <= CAP);
        }
    };
    std::thread ts[4];
    for (int t = 0; t < 4; ++t) ts[t] = std::thread(worker, t);
    for (auto& th : ts) th.join();
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrent();
    return 0;
}
