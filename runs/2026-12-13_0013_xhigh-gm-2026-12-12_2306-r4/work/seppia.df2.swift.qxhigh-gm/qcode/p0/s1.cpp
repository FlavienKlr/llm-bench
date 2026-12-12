#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <utility>

// Thread-safe LRU cache. Front of items_ = most recently used; back = eviction candidate.
template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t cap) : cap_(cap) { assert(cap > 0); }

    bool get(const K& key, V& out) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.splice(items_.begin(), items_, it->second);  // mark as MRU
        out = it->second->second;
        return true;
    }

    void put(const K& key, const V& val) {
        std::lock_guard<std::mutex> lk(mu_);
        if (auto it = map_.find(key); it != map_.end()) {   // update in place
            it->second->second = val;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        items_.emplace_front(key, val);
        map_[key] = items_.begin();
        if (items_.size() > cap_) {                         // capacity eviction
            map_.erase(items_.back().first);
            items_.pop_back();
        }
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
    std::size_t cap_;
    mutable std::mutex mu_;
    std::list<std::pair<K, V>> items_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // --- eviction order ---
    LRUCache<int, int> c(3);
    c.put(1, 10); c.put(2, 20); c.put(3, 30);
    int v = 0;
    assert(c.get(1, v) && v == 10);   // 1 becomes MRU; LRU is now 2
    c.put(4, 40);                     // must evict key 2
    assert(!c.get(2, v));
    assert(c.get(1, v) && v == 10);
    assert(c.get(3, v) && v == 30);
    assert(c.get(4, v) && v == 40);
    assert(c.size() == 3);

    // --- update of existing key (no size growth, value refreshed) ---
    c.put(1, 111);
    assert(c.get(1, v) && v == 111);
    assert(c.size() == 3);

    // --- erase ---
    assert(c.erase(4));
    assert(!c.get(4, v));
    assert(!c.erase(4));              // second erase misses
    assert(c.size() == 2);
    c.put(5, 50);                     // now full again: 1, 3, 5
    c.put(6, 60);                     // evicts LRU (3, untouched since first put)
    assert(!c.get(3, v));
    assert(c.get(5, v) && v == 50);

    // --- concurrent access from 4 threads ---
    LRUCache<int, int> shared(50);
    auto worker = [&shared](int id) {
        for (int i = 0; i < 2000; ++i) {
            shared.put(id * 1000 + i % 200, i);
            int out = 0;
            shared.get(id * 1000 + i % 200, out);
            if (i % 7 == 0) shared.erase(id * 1000 + (i + 1) % 200);
        }
    };
    std::thread t1(worker, 0), t2(worker, 1), t3(worker, 2), t4(worker, 3);
    t1.join(); t2.join(); t3.join(); t4.join();
    assert(shared.size() <= 50);

    return 0;
}
