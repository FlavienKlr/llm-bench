#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <thread>
#include <unordered_map>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t cap) : capacity_(cap) {}

    std::optional<V> get(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        items_.splice(items_.begin(), items_, it->second.second);
        return it->second.first;
    }

    void put(const K& key, const V& value) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing value
            it->second.first = value;
            items_.splice(items_.begin(), items_, it->second.second);
            return;
        }
        if (items_.size() >= capacity_) {
            // Evict least recently used (back of list)
            auto last = items_.back();
            map_.erase(last.first);
            items_.pop_back();
        }
        items_.push_front(key);
        map_[key] = {value, items_.begin()};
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

    std::size_t capacity() const { return capacity_; }

private:
    std::size_t capacity_;
    mutable std::shared_mutex mu_;
    std::list<K> items_; // front = most recently used
    std::unordered_map<K, std::pair<V, typename std::list<K>::iterator>> map_;
};

int main() {
    // --- Basic put and get ---
    LRUCache<int, std::string> cache(3);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");
    assert(cache.get(1).value() == "one");
    assert(cache.get(2).value() == "two");
    assert(cache.get(3).value() == "three");
    assert(cache.size() == 3);

    // --- Eviction order: accessing 1 makes 2 the LRU ---
    assert(cache.get(1).value() == "one"); // 1 becomes MRU; order: 1,3,2
    cache.put(4, "four"); // evicts 2 (LRU)
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == "one");
    assert(cache.get(3).value() == "three");
    assert(cache.get(4).value() == "four");

    // --- Update existing key (does not grow size, updates LRU position) ---
    cache.put(3, "THREE");
    assert(cache.size() == 3);
    assert(cache.get(3).value() == "THREE");
    // After updating 3: 3 is MRU; 4 then 1
    cache.put(5, "five"); // evicts 1 (LRU)
    assert(!cache.get(1).has_value());
    assert(cache.get(3).value() == "THREE");
    assert(cache.get(4).value() == "four");
    assert(cache.get(5).value() == "five");

    // --- Erase ---
    assert(cache.erase(4) == true);
    assert(cache.erase(4) == false);
    assert(cache.size() == 2);
    assert(!cache.get(4).has_value());

    // --- Capacity = 1 ---
    LRUCache<int, int> tiny(1);
    tiny.put(10, 100);
    assert(tiny.get(10).value() == 100);
    tiny.put(20, 200);
    assert(!tiny.get(10).has_value());
    assert(tiny.get(20).value() == 200);

    // --- Concurrent access from 4 threads ---
    LRUCache<int, int> cc(50);
    constexpr int num_threads = 4;
    constexpr int ops_per_thread = 5000;
    std::thread threads[num_threads];

    for (int t = 0; t < num_threads; ++t) {
        threads[t] = std::thread([&cc, t]() {
            for (int i = 0; i < ops_per_thread; ++i) {
                int key = (t * ops_per_thread + i) % 200;
                if (i % 3 == 0) {
                    cc.put(key, key * 10 + t);
                } else if (i % 3 == 1) {
                    auto val = cc.get(key);
                    (void)val; // just ensure no crash/race
                } else {
                    cc.erase(key);
                }
            }
        });
    }
    for (auto& th : threads) th.join();

    // Sanity: size never exceeds capacity
    assert(cc.size() <= cc.capacity());

    // --- Eviction with get as refresh ---
    LRUCache<char, int> c2(2);
    c2.put('a', 1);
    c2.put('b', 2);
    assert(c2.get('a').value() == 1); // a becomes MRU
    c2.put('c', 3); // evicts b
    assert(!c2.get('b').has_value());
    assert(c2.get('a').value() == 1);
    assert(c2.get('c').value() == 3);

    return 0;
}
