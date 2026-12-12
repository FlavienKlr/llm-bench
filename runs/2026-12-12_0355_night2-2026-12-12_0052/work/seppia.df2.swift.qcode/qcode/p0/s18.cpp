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
    explicit LRUCache(size_t capacity) : cap_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lk(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second);
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lk(mtx_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (order_.size() >= cap_) {
            map_.erase(order_.back().first);
            order_.pop_back();
        }
        order_.push_front({key, value});
        map_[key] = order_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lk(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second);
        map_.erase(it);
        return true;
    }

    size_t size() const {
        std::lock_guard<std::mutex> lk(mtx_);
        return map_.size();
    }

private:
    size_t cap_;
    std::mutex mtx_;
    std::list<std::pair<K, V>> order_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

int main() {
    // --- Eviction order ---
    {
        LRUCache<int, std::string> c(3);
        c.put(1, "one");
        c.put(2, "two");
        c.put(3, "three");
        // order: 3, 2, 1
        // access 1 to make it most recent
        auto v = c.get(1);
        assert(v.has_value() && v.value() == "one");
        // order: 1, 3, 2 → evict 2
        c.put(4, "four");
        assert(c.size() == 3);
        assert(!c.get(2).has_value());
        assert(c.get(1).has_value());
        assert(c.get(3).has_value());
        assert(c.get(4).has_value());
    }

    // --- Update existing key ---
    {
        LRUCache<int, int> c(2);
        c.put(1, 10);
        c.put(2, 20);
        c.put(1, 100); // update, not insert
        assert(c.size() == 2);
        assert(c.get(1).value() == 100);
        // 2 should still be present
        assert(c.get(2).value() == 20);
    }

    // --- Erase ---
    {
        LRUCache<std::string, int> c(3);
        c.put("a", 1);
        c.put("b", 2);
        c.put("c", 3);
        assert(c.erase("b"));
        assert(!c.erase("b")); // already erased
        assert(c.size() == 2);
        assert(!c.get("b").has_value());
        assert(c.get("a").has_value());
        assert(c.get("c").has_value());
    }

    // --- Concurrent access from 4 threads ---
    {
        LRUCache<int, int> c(50);
        // Pre-fill
        for (int i = 0; i < 50; ++i) c.put(i, i * 10);

        std::thread threads[4];
        for (int t = 0; t < 4; ++t) {
            threads[t] = std::thread([&c, t]() {
                for (int i = 0; i < 500; ++i) {
                    int key = (t * 17 + i) % 100;
                    c.put(key, key + t);
                    auto val = c.get(key);
                    if (val) {
                        // just exercise read; no correctness check on value
                        // since other threads may have overwritten
                        (void)val.value();
                    }
                    if (i % 50 == 0) c.erase(key);
                    (void)c.size();
                }
            });
        }
        for (auto& th : threads) th.join();
        // If we reach here without crash/data-race, concurrency is safe
        assert(c.size() <= 50);
    }

    return 0;
}
