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
public:
    explicit LRUCache(std::size_t capacity) : cap_(capacity) {}

    std::optional<V> get(const K& key) {
        std::unique_lock<std::shared_mutex> lk(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, it->second.second);
        return it->second.first;
    }

    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lk(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second.first = value;
            order_.splice(order_.begin(), order_, it->second.second);
            return;
        }
        if (map_.size() >= cap_) {
            auto& back = order_.back();
            map_.erase(back.first);
            order_.pop_back();
        }
        order_.push_front(key);
        map_[key] = {value, order_.begin()};
    }

    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lk(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second.second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lk(mu_);
        return map_.size();
    }

private:
    struct Entry { V val; decltype(order_.begin()) iter; };
    std::size_t cap_;
    mutable std::shared_mutex mu_;
    std::list<K> order_;
    std::unordered_map<K, Entry> map_;
};

// ─── Helpers ───────────────────────────────────────────────────────────────────

std::string int_to_str(int v) { return std::to_string(v); }

// ─── Unit Tests ────────────────────────────────────────────────────────────────

void test_basic_get_put() {
    LRUCache<int, int> c(3);
    c.put(1, 100);
    c.put(2, 200);
    assert(c.get(1).value() == 100);
    assert(c.get(2).value() == 200);
    assert(!c.get(3).has_value());
}

void test_eviction_order() {
    LRUCache<int, int> c(3);
    c.put(1, 10); c.put(2, 20); c.put(3, 30);
    // Access 1 to make 2 the LRU
    assert(c.get(1).value() == 10);
    // Insert 4 → evicts 2 (LRU)
    c.put(4, 40);
    assert(!c.get(2).has_value());
    assert(c.get(1).value() == 10);
    assert(c.get(3).value() == 30);
    assert(c.get(4).value() == 40);
}

void test_update_existing_key() {
    LRUCache<std::string, int> c(2);
    c.put("a", 1);
    c.put("b", 2);
    c.put("a", 10); // update — "a" is now MRU, "b" stays
    assert(c.get("a").value() == 10);
    c.put("c", 3); // evicts "b"
    assert(!c.get("b").has_value());
    assert(c.get("a").value() == 10);
    assert(c.get("c").value() == 3);
}

void test_erase() {
    LRUCache<int, int> c(3);
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    assert(c.erase(2));
    assert(!c.get(2).has_value());
    assert(!c.erase(99));
    assert(c.size() == 2);
}

void test_concurrent_access() {
    LRUCache<int, int> cache(50);
    constexpr int kThreads = 4;
    constexpr int kOps = 5000;

    std::thread workers[kThreads];
    for (int t = 0; t < kThreads; ++t) {
        workers[t] = std::thread([&cache, t]() {
            for (int i = 0; i < kOps; ++i) {
                int key = (t * kOps + i) % 200;
                cache.put(key, key * 10 + t);
                cache.get(key);
                if (i % 7 == 0) cache.erase(key);
            }
        });
    }
    for (auto& w : workers) w.join();
    // If we get here without crashing/deadlock, concurrency test passes
    assert(cache.size() <= 50);
}

// ─── Main ──────────────────────────────────────────────────────────────────────

int main() {
    test_basic_get_put();
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_concurrent_access();
    // All assertions passed
    return 0;
}
