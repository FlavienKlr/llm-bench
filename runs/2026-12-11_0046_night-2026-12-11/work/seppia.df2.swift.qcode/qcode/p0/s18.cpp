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
    std::shared_mutex mtx_;
    std::size_t cap_;
    std::unordered_map<K, typename std::list<std::pair<K,V>>::iterator> map_;
    std::list<std::pair<K,V>> list_;  // front = MRU, back = LRU

public:
    explicit LRUCache(std::size_t cap) : cap_(cap) { assert(cap_ > 0); }

    std::optional<V> get(const K& key) {
        std::unique_lock<std::shared_mutex> lk(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        list_.splice(list_.begin(), list_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& val) {
        std::unique_lock<std::shared_mutex> lk(mtx_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = val;
            list_.splice(list_.begin(), list_, it->second);
            return;
        }
        if (map_.size() >= cap_) {
            map_.erase(list_.back().first);
            list_.pop_back();
        }
        list_.emplace_front(key, val);
        map_[key] = list_.begin();
    }

    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lk(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lk(mtx_);
        return map_.size();
    }
};

int main() {
    // Basic put/get
    {
        LRUCache<int, std::string> c(3);
        c.put(1, "one"); c.put(2, "two"); c.put(3, "three");
        assert(c.get(1).value() == "one");
        assert(c.get(2).value() == "two");
        assert(c.get(3).value() == "three");
        assert(!c.get(99).has_value());
        assert(c.size() == 3);
    }

    // Eviction order (LRU is last accessed)
    {
        LRUCache<int, int> c(3);
        c.put(1, 1); c.put(2, 2); c.put(3, 3);
        c.get(1); // 1 becomes MRU; order: 1(MRU), 3, 2(LRU)
        c.put(4, 4); // evicts 2
        assert(!c.get(2).has_value());
        assert(c.get(1).has_value());
        assert(c.get(3).has_value());
        assert(c.get(4).value() == 4);
    }

    // Update existing key
    {
        LRUCache<int, int> c(3);
        c.put(1, 10); c.put(2, 20); c.put(3, 30);
        c.put(1, 100); // update
        assert(c.get(1).value() == 100);
        assert(c.size() == 3);
        // 1 is now MRU; LRU is 2
        c.put(4, 40); // evicts 2
        assert(!c.get(2).has_value());
        assert(c.get(1).value() == 100);
    }

    // Erase
    {
        LRUCache<int, int> c(3);
        c.put(1, 1); c.put(2, 2); c.put(3, 3);
        assert(c.erase(2));
        assert(!c.get(2).has_value());
        assert(c.size() == 2);
        assert(!c.erase(2)); // already erased
        assert(c.get(1).has_value());
        assert(c.get(3).has_value());
    }

    // Concurrent access from 4 threads
    {
        LRUCache<int, int> c(50);
        std::vector<std::thread> threads;
        for (int t = 0; t < 4; ++t) {
            threads.emplace_back([&c, t]() {
                for (int i = 0; i < 500; ++i) {
                    int key = (t * 500 + i) % 200;
                    c.put(key, key * 10 + t);
                    c.get(key);
                    if (i % 7 == 0) c.erase(key);
                }
            });
        }
        for (auto& th : threads) th.join();
        // No crash / deadlock means success
    }

    return 0;
}
