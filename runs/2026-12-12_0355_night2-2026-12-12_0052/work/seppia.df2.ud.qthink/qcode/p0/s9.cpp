#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Thread-safe LRU cache. Front of list = most recently used.
template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {
        assert(capacity > 0 && "capacity must be > 0");
    }

    // Returns cached value or std::nullopt; marks entry as most recently used.
    std::optional<V> get(const K& key) {
        std::shared_lock<std::shared_mutex> rl(m_);
        auto it = index_.find(key);
        if (it == index_.end()) return std::nullopt;
        std::unique_lock<std::shared_mutex> wl(m_);
        // Re-check after upgrade (another thread may have erased it).
        it = index_.find(key);
        if (it == index_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second);
        return it->second->second;
    }

    // Inserts or updates a key; evicts least recently used if over capacity.
    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> wl(m_);
        auto it = index_.find(key);
        if (it != index_.end()) {
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        order_.push_front({key, value});
        index_[key] = order_.begin();
        if (order_.size() > capacity_) {
            index_.erase(order_.back().first);
            order_.pop_back();
        }
    }

    // Returns true if a key was removed.
    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> wl(m_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        order_.erase(it->second);
        index_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> rl(m_);
        return index_.size();
    }

private:
    std::size_t capacity_;
    mutable std::shared_mutex m_;
    std::list<std::pair<K, V>> order_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> index_;
};

int main() {
    // --- eviction order ---
    {
        LRUCache<int, int> c(2);
        c.put(1, 10);
        c.put(2, 20);
        c.get(1);            // 1 is now most recent
        c.put(3, 30);        // evicts 2 (LRU)
        assert(!c.get(2).has_value());
        assert(c.get(1).value() == 10);
        assert(c.get(3).value() == 30);
        assert(c.size() == 2);
    }

    // --- updates of existing keys do not evict ---
    {
        LRUCache<std::string, int> c(3);
        c.put("a", 1);
        c.put("b", 2);
        c.put("a", 99);      // update
        assert(c.size() == 2);
        assert(c.get("a").value() == 99);
        assert(c.get("b").value() == 2);
    }

    // --- erase ---
    {
        LRUCache<int, int> c(3);
        c.put(1, 1);
        c.put(2, 2);
        assert(c.erase(1) == true);
        assert(c.erase(1) == false);
        assert(!c.get(1).has_value());
        assert(c.get(2).has_value());
        assert(c.size() == 1);
    }

    // --- concurrent access from 4 threads ---
    {
        constexpr int kKeys = 200, kIters = 500;
        LRUCache<int, int> c(64);
        std::vector<std::thread> threads;
        for (int t = 0; t < 4; ++t) {
            threads.emplace_back([&c, t] {
                for (int i = 0; i < kIters; ++i) {
                    int k = (t * kIters + i) % kKeys;
                    c.put(k, k * 10 + t);
                    (void)c.get(k);
                    if (i % 50 == 49) c.erase(k);
                }
            });
        }
        for (auto& th : threads) th.join();
        assert(c.size() <= 64);
        assert(c.size() > 0);
    }

    assert(true);  // placeholder so assert is not optimized away entirely
    return 0;
}
