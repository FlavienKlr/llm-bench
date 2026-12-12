#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <cassert>
#include <thread>

template<typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (order_.size() >= capacity_) {
            map_.erase(order_.back().first);
            order_.pop_back();
        }
        order_.push_front({key, value});
        map_[key] = order_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() { std::lock_guard<std::mutex> l(mutex_); return map_.size(); }

private:
    using Item = std::pair<K, V>;
    std::size_t capacity_;
    std::list<Item> order_;
    std::unordered_map<K, typename std::list<Item>::iterator> map_;
    std::mutex mutex_;
};

int main() {
    // Eviction order
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 10);
        cache.put(2, 20);
        cache.put(3, 30);
        assert(cache.get(1).value() == 10);
        cache.put(4, 40); // evicts 2
        assert(!cache.get(2).has_value());
        assert(cache.get(1).value() == 10);
        assert(cache.get(3).value() == 30);
        assert(cache.get(4).value() == 40);
    }
    // Update existing key
    {
        LRUCache<std::string, int> cache(2);
        cache.put("a", 1);
        cache.put("b", 2);
        cache.put("a", 99); // update, "a" becomes most recent
        cache.put("c", 3); // evicts "b"
        assert(!cache.get("b").has_value());
        assert(cache.get("a").value() == 99);
        assert(cache.get("c").value() == 3);
        assert(cache.size() == 2);
    }
    // Erase
    {
        LRUCache<int, int> cache(3);
        cache.put(1, 1);
        cache.put(2, 2);
        assert(cache.erase(1));
        assert(!cache.erase(1));
        assert(!cache.get(1).has_value());
        assert(cache.get(2).value() == 2);
        assert(cache.size() == 1);
    }
    // Concurrent access from 4 threads
    {
        LRUCache<int, int> cache(50);
        constexpr int num_ops = 5000;
        auto worker = [&cache](int id) {
            for (int i = 0; i < num_ops; ++i) {
                int key = (id * num_ops + i) % 100;
                cache.put(key, key * 2);
                auto val = cache.get(key);
                (void)val;
                if (i % 7 == 0) cache.erase(key);
            }
        };
        std::thread t0(worker, 0);
        std::thread t1(worker, 1);
        std::thread t2(worker, 2);
        std::thread t3(worker, 3);
        t0.join(); t1.join(); t2.join(); t3.join();
        assert(cache.size() <= 50);
    }
    return 0;
}
