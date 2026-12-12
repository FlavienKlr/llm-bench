#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    // Returns the value and marks the key most-recently-used, or nullopt.
    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return std::nullopt;
        items_.splice(items_.begin(), items_, it->second); // front = MRU
        return std::optional<V>(it->second->second);
    }

    // Inserts or updates a key; evicts least-recently-used if over capacity.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mu_);
        if (capacity_ == 0) return;
        auto it = index_.find(key);
        if (it != index_.end()) {                    // update existing key
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        items_.emplace_front(key, value);
        index_[key] = items_.begin();
        if (items_.size() > capacity_) {             // evict LRU (back)
            index_.erase(items_.back().first);
            items_.pop_back();
        }
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        items_.erase(it->second);
        index_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mu_);
        return items_.size();
    }

private:
    mutable std::mutex mu_;
    std::size_t capacity_;
    std::list<std::pair<K, V>> items_; // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> index_;
};

int main() {
    LRUCache<int, std::string> c(3);

    // --- eviction order: get(1) makes 1 MRU, so put(4) evicts 2 (LRU) ---
    c.put(1, "one"); c.put(2, "two"); c.put(3, "three");
    assert(c.get(1) == std::optional<std::string>("one"));
    c.put(4, "four");
    assert(!c.get(2).has_value());
    assert(c.get(1) && c.get(3) && c.get(4));
    assert(c.size() == 3);

    // --- update of an existing key changes value and recency ---
    c.put(3, "THREE");                       // now MRU->LRU: 3,4,1
    assert(*c.get(3) == "THREE");
    c.put(5, "five");                        // evicts 1 (LRU)
    assert(!c.get(1).has_value());
    assert(*c.get(3) == "THREE");

    // --- erase ---
    assert(c.erase(4));
    assert(!c.get(4).has_value());
    assert(!c.erase(42));                    // missing key
    assert(c.size() == 2);

    // --- zero-capacity cache stores nothing ---
    LRUCache<int, int> z(0);
    z.put(1, 1);
    assert(z.size() == 0 && !z.get(1).has_value());

    // --- concurrent access from 4 threads ---
    LRUCache<std::string, int> cc(100);
    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t) {
        threads.emplace_back([&cc, t] {
            for (int i = 0; i < 1000; ++i) {
                std::string key = "t" + std::to_string(t) + "-" + std::to_string(i);
                cc.put(key, i);
                cc.get(key);
                if (i % 10 == 0) cc.erase("missing-" + std::to_string(i));
            }
        });
    }
    for (auto& th : threads) th.join();
    assert(cc.size() == 100); // bounded by capacity after concurrent churn

    assert(true); // all unit tests passed
    return 0;
}
