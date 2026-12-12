#include <cassert>
#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <thread>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t cap) : capacity_(cap) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        list_.splice(list_.begin(), list_, it->second.second);
        it->second.second = list_.begin();
        return it->second.first;
    }

    void put(const K& key, const V& val) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second.first = val;
            list_.splice(list_.begin(), list_, it->second.second);
            it->second.second = list_.begin();
            return;
        }
        if (list_.size() >= capacity_) {
            map_.erase(list_.back().first);
            list_.pop_back();
        }
        list_.push_front({key, val});
        map_[key] = {val, list_.begin()};
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        list_.erase(it->second.second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mtx_);
        return map_.size();
    }

private:
    std::size_t capacity_;
    std::mutex mtx_;
    std::list<std::pair<K, V>> list_;
    std::unordered_map<K, std::pair<V, typename std::list<std::pair<K, V>>::iterator>> map_;
};

int main() {
    // Eviction order test
    {
        LRUCache<int, int> c(3);
        c.put(1, 10); c.put(2, 20); c.put(3, 30);
        assert(c.get(1).value() == 10);
        c.put(4, 40); // evicts 2 (least recently used)
        assert(!c.get(2).has_value());
        assert(c.get(1).value() == 10);
        assert(c.get(3).value() == 30);
        assert(c.get(4).value() == 40);
    }

    // Update existing key test
    {
        LRUCache<int, int> c(2);
        c.put(1, 10); c.put(2, 20);
        c.put(1, 99); // update, not insert
        assert(c.size() == 2);
        assert(c.get(1).value() == 99);
        assert(c.get(2).value() == 20);
        c.put(3, 30); // evicts 2 (LRU after update of 1)
        assert(!c.get(2).has_value());
        assert(c.get(1).value() == 99);
    }

    // Erase test
    {
        LRUCache<int, int> c(3);
        c.put(1, 1); c.put(2, 2); c.put(3, 3);
        assert(c.erase(2));
        assert(!c.get(2).has_value());
        assert(c.size() == 2);
        assert(!c.erase(99));
        c.put(4, 4);
        assert(!c.get(1).has_value()); // 1 was LRU
    }

    // Concurrent access test
    {
        LRUCache<int, int> c(100);
        constexpr int N = 500;
        std::thread t1([&]() { for (int i = 0; i < N; ++i) c.put(i, i * 2); });
        std::thread t2([&]() { for (int i = 0; i < N; ++i) c.get(i); });
        std::thread t3([&]() { for (int i = 0; i < N; ++i) c.erase(i); });
        std::thread t4([&]() { for (int i = N; i < 2 * N; ++i) c.put(i, i); });
        t1.join(); t2.join(); t3.join(); t4.join();
        assert(c.size() <= 100);
    }

    return 0;
}
