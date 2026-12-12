#include <cassert>
#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <thread>
#include <string>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t cap) : capacity_(cap) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        items_.splice(items_.begin(), items_, it->second.second);
        return it->second.first;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second.first = value;
            items_.splice(items_.begin(), items_, it->second.second);
            return;
        }
        if (items_.size() == capacity_) {
            auto last = items_.back();
            map_.erase(last.first);
            items_.pop_back();
        }
        items_.push_front({key, value});
        map_[key] = {value, items_.begin()};
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second.second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mtx_);
        return items_.size();
    }

private:
    using ListIt = typename std::list<std::pair<K, V>>::iterator;
    std::size_t capacity_;
    std::list<std::pair<K, V>> items_;
    std::unordered_map<K, std::pair<V, ListIt>> map_;
    mutable std::mutex mtx_;
};

int main() {
    // Eviction order test
    {
        LRUCache<int, std::string> c(3);
        c.put(1, "one"); c.put(2, "two"); c.put(3, "three");
        assert(c.get(1).value() == "one");   // 1 becomes MRU
        c.put(4, "four");                     // evicts 2 (LRU)
        assert(!c.get(2).has_value());
        assert(c.get(1).has_value());
        assert(c.get(3).has_value());
        assert(c.get(4).has_value());
    }

    // Update existing key
    {
        LRUCache<int, int> c(3);
        c.put(1, 10); c.put(2, 20); c.put(3, 30);
        c.put(1, 100);
        assert(c.get(1).value() == 100);
        assert(c.size() == 3);
        c.put(4, 40); // evicts 2 (LRU after 1 was updated)
        assert(!c.get(2).has_value());
        assert(c.get(1).value() == 100);
    }

    // Erase test
    {
        LRUCache<int, int> c(3);
        c.put(1, 1); c.put(2, 2); c.put(3, 3);
        assert(c.erase(2));
        assert(!c.get(2).has_value());
        assert(!c.erase(2)); // already erased
        assert(c.size() == 2);
        c.put(4, 4);
        assert(c.size() == 3);
        assert(c.get(1).has_value());
    }

    // Concurrent access from 4 threads
    {
        LRUCache<int, int> c(50);
        std::thread threads[4];
        for (int t = 0; t < 4; ++t) {
            threads[t] = std::thread([&c, t]() {
                for (int i = 0; i < 1000; ++i) {
                    int key = (t * 1000 + i) % 200;
                    c.put(key, t * 10000 + i);
                    auto val = c.get(key);
                    if (val) { (void)val.value(); }
                    if (i % 17 == 0) c.erase(key);
                }
            });
        }
        for (auto& th : threads) th.join();
    }

    return 0;
}
