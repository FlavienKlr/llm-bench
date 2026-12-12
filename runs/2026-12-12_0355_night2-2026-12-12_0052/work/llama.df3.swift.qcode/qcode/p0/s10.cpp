#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <cassert>
#include <string>
#include <thread>
#include <random>

template<typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t cap) : capacity_(cap) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& val) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = val;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (order_.size() == capacity_) {
            map_.erase(order_.back().first);
            order_.pop_back();
        }
        order_.push_front({key, val});
        map_[key] = order_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mu_);
        return map_.size();
    }

private:
    using ListIt = typename std::list<std::pair<K,V>>::iterator;
    std::size_t capacity_;
    mutable std::mutex mu_;
    std::list<std::pair<K,V>> order_;
    std::unordered_map<K, ListIt> map_;
};

int main() {
    // Test eviction order
    {
        LRUCache<int,int> c(3);
        c.put(1,10); c.put(2,20); c.put(3,30);
        assert(c.get(1).value() == 10); // 1 becomes MRU
        c.put(4,40); // evicts 2 (LRU)
        assert(c.get(2) == std::nullopt);
        assert(c.get(1).value() == 10);
        assert(c.get(3).value() == 30);
        assert(c.get(4).value() == 40);
    }

    // Test update existing key
    {
        LRUCache<int,std::string> c(2);
        c.put(1,"a"); c.put(2,"b");
        c.put(1,"updated"); // update
        assert(c.get(1).value() == "updated");
        assert(c.size() == 2);
    }

    // Test erase
    {
        LRUCache<int,int> c(3);
        c.put(1,1); c.put(2,2); c.put(3,3);
        assert(c.erase(2) == true);
        assert(c.get(2) == std::nullopt);
        assert(c.erase(99) == false);
        assert(c.size() == 2);
    }

    // Eviction after update promotes key
    {
        LRUCache<int,int> c(2);
        c.put(1,1); c.put(2,2);
        c.get(1);       // 1 is now MRU
        c.put(3,3);     // evicts 2
        assert(c.get(2) == std::nullopt);
        assert(c.get(1).value() == 1);
        assert(c.get(3).value() == 3);
    }

    // Concurrent access from 4 threads
    {
        LRUCache<int,int> c(50);
        std::thread threads[4];
        for (int t = 0; t < 4; ++t) {
            threads[t] = std::thread([&c, t]() {
                std::mt19937 rng(t);
                for (int i = 0; i < 2000; ++i) {
                    int key = rng() % 100;
                    if (i % 3 == 0) {
                        c.put(key, key * 10 + t);
                    } else {
                        c.get(key);
                    }
                    if (i % 5 == 0) {
                        c.erase(key);
                    }
                }
            });
        }
        for (auto& th : threads) th.join();
        assert(c.size() <= 50);
    }

    return 0;
}
