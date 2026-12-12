#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

// ───────────────────── LRUCache<K,V> ─────────────────────
template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t cap) : cap_(cap) {}

    // Returns cached value or nullopt
    std::optional<V> get(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (MRU)
        items_.splice(items_.begin(), items_, it->second.second);
        return it->second.first;
    }

    void put(const K& key, const V& val) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second.first = val;
            items_.splice(items_.begin(), items_, it->second.second);
            return;
        }
        if (items_.size() == cap_) {
            auto& back = items_.back();
            map_.erase(back.first);
            items_.pop_back();
        }
        items_.emplace_front(key, val);
        map_[key] = {val, items_.begin()};
    }

    bool erase(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second.second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock lock(mu_);
        return map_.size();
    }

private:
    struct Entry {
        V val;
        typename std::list<std::pair<K, V>>::iterator list_it;
    };
    std::size_t cap_;
    mutable std::shared_mutex mu_;
    std::list<std::pair<K, V>> items_;   // front = MRU, back = LRU
    std::unordered_map<K, Entry> map_;
};

// ───────────────────── Unit Tests ─────────────────────
void test_basic_eviction() {
    LRUCache<int, std::string> cache(3);
    cache.put(1, "a");
    cache.put(2, "b");
    cache.put(3, "c");
    assert(cache.get(1).value() == "a");  // 1 is now MRU; 2 is LRU
    cache.put(4, "d");                    // evicts 2
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == "a");
    assert(cache.get(3).value() == "c");
    assert(cache.get(4).value() == "d");
}

void test_update_existing() {
    LRUCache<int, int> cache(2);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(1, 99);  // update, not insert
    assert(cache.size() == 2);
    assert(cache.get(1).value() == 99);
    cache.put(3, 30);  // evicts 2 (LRU)
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == 99);
    assert(cache.get(3).value() == 30);
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 1);
    cache.put(2, 2);
    cache.put(3, 3);
    assert(cache.erase(2));
    assert(!cache.get(2).has_value());
    assert(cache.size() == 2);
    assert(!cache.erase(99));
}

void test_concurrent() {
    LRUCache<int, int> cache(50);
    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t) {
        threads.emplace_back([&cache, t]() {
            for (int i = 0; i < 500; ++i) {
                int key = (t * 500 + i) % 100;
                cache.put(key, i);
                cache.get(key);
                if (i % 7 == 0) cache.erase(key);
            }
        });
    }
    for (auto& th : threads) th.join();
    // Just verify no crash / deadlock; cache still usable
    cache.put(42, 1);
    assert(cache.get(42).value() == 1);
}

int main() {
    test_basic_eviction();
    test_update_existing();
    test_erase();
    test_concurrent();
    return 0;
}
