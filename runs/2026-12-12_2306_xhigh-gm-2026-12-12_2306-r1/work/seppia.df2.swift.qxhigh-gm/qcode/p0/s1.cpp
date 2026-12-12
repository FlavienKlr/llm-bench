#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    // Returns true and fills 'out' if key exists; marks key as most recently used.
    bool get(const K& key, V& out) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.splice(order_.begin(), order_, it->second); // front = MRU
        out = it->second->second;
        return true;
    }

    // Inserts or updates key; evicts least recently used entry if over capacity.
    void put(const K& key, const V& value) {
        if (capacity_ == 0) return;
        std::lock_guard<std::mutex> lk(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        order_.emplace_front(key, value);
        map_.emplace(key, order_.begin());
        ++size_;
        while (size_ > capacity_) {
            map_.erase(order_.back().first);
            order_.pop_back();
            --size_;
        }
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second);
        map_.erase(it);
        --size_;
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lk(mu_);
        return size_;
    }

private:
    mutable std::mutex mu_;
    std::list<std::pair<K, V>> order_; // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
    std::size_t capacity_, size_ = 0;
};

int main() {
    // --- eviction order ---
    {
        LRUCache<int, int> c(3);
        c.put(1, 10); c.put(2, 20); c.put(3, 30);
        int v = 0;
        assert(c.get(1, v) && v == 10);          // 1 becomes MRU; LRU is now 2
        c.put(4, 40);                            // evicts 2
        assert(!c.get(2, v));
        assert(c.get(1, v) && v == 10);
        assert(c.get(3, v) && v == 30);
        assert(c.get(4, v) && v == 40);
        assert(c.size() == 3);
    }

    // --- update existing key (no growth, refreshes recency) ---
    {
        LRUCache<int, int> c(2);
        c.put(1, 10); c.put(2, 20);
        c.put(1, 111);                           // update, 1 becomes MRU
        int v = 0;
        assert(c.get(1, v) && v == 111);
        assert(c.size() == 2);
        c.put(3, 30);                            // evicts 2 (LRU), not 1
        assert(!c.get(2, v));
        assert(c.get(1, v) && v == 111);
    }

    // --- erase ---
    {
        LRUCache<int, int> c(3);
        c.put(1, 1); c.put(2, 2);
        int v = 0;
        assert(c.erase(1));
        assert(!c.erase(1));
        assert(!c.get(1, v));
        assert(c.get(2, v) && v == 2);
        assert(c.size() == 1);
    }

    // --- concurrent access from 4 threads ---
    {
        LRUCache<int, int> c(16);
        std::vector<std::thread> threads;
        for (int t = 0; t < 4; ++t) {
            threads.emplace_back([&c, t] {
                int v = 0;
                for (int i = 0; i < 1000; ++i) {
                    int key = (t * 13 + i) % 50;
                    c.put(key, i);
                    c.get(key, v);
                    if (i % 3 == 0) c.erase(key);
                }
            });
        }
        for (auto& th : threads) th.join();
        assert(c.size() <= 16);
    }

    return 0;
}
