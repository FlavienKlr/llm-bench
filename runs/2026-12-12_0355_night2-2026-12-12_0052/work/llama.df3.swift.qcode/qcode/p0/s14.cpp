#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <cassert>
#include <thread>
#include <string>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second.second);
        return it->second.first;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second.first = value;
            order_.splice(order_.begin(), order_, it->second.second);
            return;
        }
        if (order_.size() >= capacity_) {
            auto last = std::prev(order_.end());
            map_.erase(last->first);
            order_.erase(last);
        }
        order_.push_front({key, value});
        map_[key] = {value, order_.begin()};
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second.second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lk(mu_);
        return map_.size();
    }

private:
    std::size_t capacity_;
    mutable std::mutex mu_;
    std::list<std::pair<K, V>> order_; // front = MRU
    std::unordered_map<K, std::pair<V, typename std::list<std::pair<K, V>>::iterator>> map_;
};

int main() {
    // --- Eviction order ---
    {
        LRUCache<int, std::string> c(3);
        c.put(1, "a"); c.put(2, "b"); c.put(3, "c");
        assert(c.get(1).value() == "a"); // 1 becomes MRU
        c.put(4, "d");                   // evicts 2 (LRU)
        assert(!c.get(2).has_value());
        assert(c.get(1).has_value());
        assert(c.get(3).has_value());
        assert(c.get(4).has_value());
    }

    // --- Update existing key ---
    {
        LRUCache<int, int> c(2);
        c.put(1, 10); c.put(2, 20);
        c.put(1, 99); // update, no eviction
        assert(c.get(1).value() == 99);
        assert(c.size() == 2);
        c.put(3, 30); // evicts 2 (LRU, since 1 was just updated)
        assert(!c.get(2).has_value());
        assert(c.get(1).value() == 99);
    }

    // --- Erase ---
    {
        LRUCache<int, int> c(3);
        c.put(1, 1); c.put(2, 2); c.put(3, 3);
        assert(c.erase(2));
        assert(!c.get(2).has_value());
        assert(!c.erase(2)); // double erase returns false
        assert(c.size() == 2);
        c.put(4, 4); // evicts 1 (now LRU)
        assert(!c.get(1).has_value());
        assert(c.get(3).has_value());
    }

    // --- Concurrent access from 4 threads ---
    {
        LRUCache<int, int> c(50);
        // Pre-fill
        for (int i = 0; i < 50; ++i) c.put(i, i * 10);

        auto worker = [&c](int tid) {
            for (int i = 0; i < 1000; ++i) {
                int key = (tid * 1000 + i) % 200;
                c.put(key, key + tid);
                c.get(key);
                if (i % 10 == 0) c.erase(key);
            }
        };

        std::thread t1(worker, 1);
        std::thread t2(worker, 2);
        std::thread t3(worker, 3);
        std::thread t4(worker, 4);
        t1.join(); t2.join(); t3.join(); t4.join();
        // If no crash/deadlock, concurrency test passes.
        assert(c.size() <= 50);
    }

    return 0;
}
