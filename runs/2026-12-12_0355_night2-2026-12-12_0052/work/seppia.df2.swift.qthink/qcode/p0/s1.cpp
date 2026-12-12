#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    // Returns value if key exists (and marks it most-recently-used), else nullopt.
    std::optional<V> get(const K& key) {
        std::unique_lock<std::shared_mutex> lk(mx_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_.back(), it->second.orderIt); // MRU
        return it->second.value;
    }

    // Inserts or updates; evicts least-recently-used if over capacity.
    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lk(mx_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second.value = value;
            order_.splice(order_.begin(), order_.back(), it->second.orderIt);
            return;
        }
        if (map_.size() == capacity_) {
            map_.erase(order_.back().first);
            order_.pop_back();
        }
        order_.push_front(key);
        map_[key] = Entry{value, order_.begin()};
    }

    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lk(mx_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second.orderIt);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lk(mx_);
        return map_.size();
    }

    // For tests: least-recently-used key first.
    std::vector<K> orderLRU() const {
        std::shared_lock<std::shared_mutex> lk(mx_);
        std::vector<K> out;
        for (const auto& p : order_) out.push_back(p.first);
        return out; // front is MRU, back is LRU
    }

private:
    struct Entry { V value; typename std::list<K>::iterator orderIt; };
    std::size_t capacity_;
    mutable std::shared_mutex mx_;
    std::list<K> order_; // front = MRU, back = LRU
    std::unordered_map<K, Entry> map_;
};

int main() {
    // Eviction order: capacity 2; touching key 1 keeps it over key 2.
    {
        LRUCache<int, int> c(2);
        c.put(1, 100);
        c.put(2, 200);
        assert(*c.get(1) == 100);   // 1 becomes MRU
        c.put(3, 300);              // evicts LRU key 2
        assert(!c.get(2).has_value());
        assert(*c.get(1) == 100 && *c.get(3) == 300);
    }
    // Update existing key does not grow size or change eviction victim.
    {
        LRUCache<int, int> c(2);
        c.put(1, 10);
        c.put(2, 20);
        c.put(1, 11);               // update, no eviction
        assert(c.size() == 2);
        c.put(3, 30);               // evicts 2
        assert(!c.get(2).has_value() && *c.get(1) == 11 && *c.get(3) == 30);
    }
    // Erase.
    {
        LRUCache<int, int> c(3);
        c.put(1, 1); c.put(2, 2);
        assert(c.erase(1));
        assert(!c.erase(1));
        assert(!c.get(1).has_value());
        assert(c.size() == 1 && *c.get(2) == 2);
    }
    // Concurrent access from 4 threads.
    {
        LRUCache<int, int> c(50);
        std::vector<std::thread> ts;
        for (int t = 0; t < 4; ++t) {
            ts.emplace_back([&c, t] {
                for (int i = 0; i < 2000; ++i) {
                    int key = (t * 2000 + i) % 100;
                    c.put(key, i);
                    (void)c.get(key);
                    if (i % 3 == 0) c.erase(key);
                }
            });
        }
        for (auto& th : ts) th.join();
        assert(c.size() <= 50);
    }
    return 0;
}
