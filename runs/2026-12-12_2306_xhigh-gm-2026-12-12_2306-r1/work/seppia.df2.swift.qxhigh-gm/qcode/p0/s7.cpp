#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) { assert(capacity >= 1); }

    bool get(const K& key, V& out) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.splice(items_.begin(), items_, it->second);  // mark MRU
        out = it->second->second;
        return true;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {  // update existing: refresh value and recency
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        if (items_.size() >= capacity_) {  // evict least recently used (back)
            map_.erase(items_.back().first);
            items_.pop_back();
        }
        items_.emplace_front(key, value);
        map_.emplace(key, items_.begin());
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lk(mu_);
        return map_.size();
    }

private:
    using ListIt = typename std::list<std::pair<K, V>>::iterator;
    mutable std::mutex mu_;
    std::size_t capacity_;
    std::list<std::pair<K, V>> items_;  // front = most recently used
    std::unordered_map<K, ListIt> map_;
};

static void testBasic() {
    LRUCache<int, int> c(2);
    int v = 0;
    assert(!c.get(42, v));
    c.put(42, 7);
    assert(c.get(42, v) && v == 7);
    assert(c.size() == 1);
    LRUCache<std::string, std::string> s(1);
    std::string sv;
    s.put("a", "x");
    assert(s.get("a", sv) && sv == "x");
}

static void testUpdate() {
    LRUCache<int, int> c(2);
    c.put(1, 10);
    c.put(1, 20);
    int v;
    assert(c.get(1, v) && v == 20);
    assert(c.size() == 1);
    c.put(1, 30);
    assert(c.get(1, v) && v == 30 && c.size() == 1);
}

static void testUpdateRefreshesRecency() {
    LRUCache<int, int> c(2);
    c.put(1, 1);
    c.put(2, 2);
    c.put(1, 100);  // 1 becomes MRU
    c.put(3, 3);    // evicts 2
    int v;
    assert(!c.get(2, v));
    assert(c.get(1, v) && v == 100);
    assert(c.get(3, v) && v == 3);
}

static void testEviction() {
    LRUCache<int, int> c(3);
    for (int i = 1; i <= 4; ++i) c.put(i, i);
    int v;
    assert(!c.get(1, v));
    for (int i = 2; i <= 4; ++i) assert(c.get(i, v) && v == i);
    assert(c.size() == 3);
}

static void testEvictionOrder() {
    LRUCache<int, int> c(3);
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    int v;
    assert(c.get(1, v));        // 1 -> MRU; LRU is now 2
    c.put(4, 4);                // evicts 2
    assert(!c.get(2, v));
    assert(c.get(1, v) && c.get(3, v) && c.get(4, v));
    assert(c.size() == 3);
}

static void testErase() {
    LRUCache<int, int> c(3);
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    int v;
    assert(c.erase(2));
    assert(c.size() == 2);
    assert(!c.get(2, v));
    assert(!c.erase(2));
    c.put(4, 4);                // LRU is now 1 (2 was erased)
    assert(!c.get(1, v));
    assert(c.get(3, v) && c.get(4, v));
    c.erase(4);
    c.put(4, 44);
    assert(c.get(4, v) && v == 44);
}

static void testConcurrent() {
    constexpr int T = 4, N = 2000, CAP = 50;
    LRUCache<int, int> c(CAP);
    std::thread workers[T];
    for (int t = 0; t < T; ++t) {
        workers[t] = std::thread([&c, t] {
            for (int i = 0; i < N; ++i) {
                int key = t * 1000 + i;
                c.put(key, key);
                int v = 0;
                assert(!c.get(key, v) || v == key);
                if (i % 7 == 0) c.erase(t * 1000 + i / 7);
                int junk;
                (void)c.get(t * 1000 + (i + 1) % N, junk);  // shared-range reads
            }
        });
    }
    for (auto& th : workers) th.join();
    assert(c.size() == static_cast<std::size_t>(CAP));  // distinct keys >> capacity
    int v = 0;
    c.put(999999, 999999);
    assert(c.get(999999, v) && v == 999999);
}

int main() {
    testBasic();
    testUpdate();
    testUpdateRefreshesRecency();
    testEviction();
    testEvictionOrder();
    testErase();
    testConcurrent();
    return 0;
}
