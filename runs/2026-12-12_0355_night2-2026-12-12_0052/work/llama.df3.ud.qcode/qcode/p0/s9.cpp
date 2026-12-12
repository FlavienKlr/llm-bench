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
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    void put(const K& key, const V& value) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            items_.erase(it->second.second);
            items_.push_front({key, value});
            it->second.second = items_.begin();
        } else {
            if (map_.size() >= capacity_) {
                auto& back = items_.back();
                map_.erase(back.key);
                items_.pop_back();
            }
            items_.push_front({key, value});
            map_[key] = {key, items_.begin()};
        }
    }

    std::optional<V> get(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        items_.splice(items_.begin(), items_, it->second.second);
        it->second.second = items_.begin();
        return it->second.first;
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
    struct Item { K key; V value; };
    struct Entry { K key; typename std::list<Item>::iterator iter; };
    mutable std::shared_mutex mu_;
    std::size_t capacity_;
    std::list<Item> items_;
    std::unordered_map<K, Entry> map_;
};

static void test_eviction_order() {
    LRUCache<int, std::string> c(3);
    c.put(1, "one"); c.put(2, "two"); c.put(3, "three");
    assert(c.get(1).value() == "one");
    c.put(4, "four");
    assert(!c.get(2).has_value());
    assert(c.get(1).value() == "one");
    assert(c.get(3).value() == "three");
    assert(c.get(4).value() == "four");
    assert(c.size() == 3);
}

static void test_update_existing_key() {
    LRUCache<int, int> c(2);
    c.put(1, 100); c.put(2, 200);
    c.put(1, 999);
    assert(c.get(1).value() == 999);
    assert(c.size() == 2);
    c.put(3, 300);
    assert(!c.get(2).has_value());
    assert(c.get(1).value() == 999);
    assert(c.get(3).value() == 300);
}

static void test_erase() {
    LRUCache<int, int> c(3);
    c.put(1, 10); c.put(2, 20); c.put(3, 30);
    assert(c.erase(2));
    assert(!c.erase(2));
    assert(!c.get(2).has_value());
    assert(c.get(1).value() == 10);
    assert(c.get(3).value() == 30);
    assert(c.size() == 2);
    // After erase, space freed for new insert
    c.put(4, 40);
    assert(c.size() == 3);
    assert(!c.get(1).has_value());
    assert(c.get(3).value() == 30);
    assert(c.get(4).value() == 40);
}

static void test_concurrent_access() {
    LRUCache<int, int> c(100);
    constexpr int num_threads = 4;
    constexpr int ops = 500;
    std::thread threads[num_threads];
    for (int t = 0; t < num_threads; ++t) {
        threads[t] = std::thread([&c, t]() {
            for (int i = 0; i < ops; ++i) {
                int key = t * 1000 + i;
                c.put(key, key * 2);
                c.get(key);
                if (i % 5 == 0) c.erase(t * 1000 + i - 1);
            }
        });
    }
    for (auto& th : threads) th.join();
    assert(c.size() <= 100);
}

static void test_lru_eviction_order_after_gets() {
    LRUCache<int, int> c(2);
    c.put(1, 1); c.put(2, 2);
    c.get(1);          // 1 becomes most recently used
    c.put(3, 3);       // should evict 2 (least recently used)
    assert(!c.get(2).has_value());
    assert(c.get(1).value() == 1);
    assert(c.get(3).value() == 3);
}

static void test_get_nonexistent() {
    LRUCache<std::string, int> c(2);
    c.put("a", 1);
    assert(!c.get("b").has_value());
    assert(!c.get("a").has_value() == false); // does exist
    assert(c.get("a").value() == 1);
}

int main() {
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_lru_eviction_order_after_gets();
    test_get_nonexistent();
    test_concurrent_access();
    std::ostringstream oss;
    oss << "All LRU cache tests passed.\n";
    fputs(oss.str().c_str(), stdout);
    return 0;
}
