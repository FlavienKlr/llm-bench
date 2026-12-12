#include <list>
#include <unordered_map>
#include <mutex>
#include <optional>
#include <cassert>
#include <thread>
#include <string>
#include <iostream>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t cap) : capacity_(cap) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        order_.splice(order_.begin(), order_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& val) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = val;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (order_.size() >= capacity_) {
            auto last = std::prev(order_.end());
            map_.erase(last->first);
            order_.pop_back();
        }
        order_.push_front({key, val});
        map_[key] = order_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second);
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
    std::list<std::pair<K, V>> order_; // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // --- Test eviction order ---
    {
        LRUCache<int, int> c(3);
        c.put(1, 10);
        c.put(2, 20);
        c.put(3, 30);
        // Access 1 to make it MRU: order becomes 1,3,2
        assert(c.get(1).value_or(0) == 10);
        c.put(4, 40); // evicts LRU=2
        assert(!c.get(2).has_value());
        assert(c.get(3).value_or(0) == 30);
        assert(c.get(4).value_or(0) == 40);
        assert(c.get(1).value_or(0) == 10);
    }

    // --- Test updates of existing keys ---
    {
        LRUCache<std::string, int> c(2);
        c.put("a", 1);
        c.put("b", 2);
        c.put("a", 99); // update, "a" becomes MRU
        assert(c.get("a").value_or(0) == 99);
        c.put("c", 3); // evicts LRU = "b"
        assert(!c.get("b").has_value());
        assert(c.get("a").value_or(0) == 99);
        assert(c.get("c").value_or(0) == 3);
    }

    // --- Test erase ---
    {
        LRUCache<int, int> c(3);
        c.put(1, 1); c.put(2, 2); c.put(3, 3);
        assert(c.erase(2));
        assert(!c.get(2).has_value());
        assert(!c.erase(2)); // already gone
        assert(c.size() == 2);
        assert(c.get(1).value_or(0) == 1);
        assert(c.get(3).value_or(0) == 3);
    }

    // --- Concurrent access from 4 threads ---
    {
        LRUCache<int, int> c(50);
        constexpr int numThreads = 4;
        constexpr int opsPerThread = 5000;
        std::atomic<int> errors{0};

        std::thread workers[numThreads];
        for (int t = 0; t < numThreads; ++t) {
            workers[t] = std::thread([&c, t, &errors]() {
                for (int i = 0; i < opsPerThread; ++i) {
                    int key = (t * opsPerThread + i) % 200;
                    c.put(key, key * 10 + t);
                    c.get(key);
                    if (i % 7 == 0) c.erase(key);
                }
            });
        }
        for (auto& w : workers) w.join();

        // Cache must not exceed capacity
        assert(c.size() <= 50);
        (void)errors;
    }

    std::cout << "All tests passed.\n";
    return 0;
}
