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
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        // Move to front (most recently used)
        items_.splice(items_.begin(), items_, it->second.it_node);
        return it->second.value;
    }

    void put(const K& key, const V& value) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing key
            it->second.value = value;
            items_.splice(items_.begin(), items_, it->second.it_node);
            return;
        }
        // Evict if at capacity
        while (map_.size() >= capacity_ && !items_.empty()) {
            auto& back = items_.back();
            map_.erase(back.first);
            items_.pop_back();
        }
        // Insert new entry at front
        items_.emplace_front(key, Entry{value, items_.begin()});
        map_[key] = Entry{value, items_.begin()};
        // Fix iterator references for all items after splice
        // We need a more robust approach — use iterator stored in list node
        rebuild_map_iterators();
    }

    bool erase(const K& key) {
        std::unique_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second.it_node);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock lock(mu_);
        return map_.size();
    }

private:
    struct Entry {
        V value;
        std::list<std::pair<K, Entry>>::iterator it_node;
    };

    void rebuild_map_iterators() {
        // Re-store correct iterators after any splice/emplace
        // We iterate the list and update each map entry's node pointer
        for (auto& item : items_) {
            map_[item.first].it_node = std::next(
                std::find_if(items_.begin(), items_.end(),
                    [&](const auto& p) { return p.first == item.first; }));
        }
    }

    std::size_t capacity_;
    mutable std::shared_mutex mu_;
    std::list<std::pair<K, Entry>> items_;
    std::unordered_map<K, Entry> map_;
};

// Specialization: store list iterator instead for safety
// Let's rewrite with a cleaner design using iterators stored externally

template <typename K, typename V>
class LRUMap {
public:
    explicit LRUMap(std::size_t cap) : cap_(cap) {}

    std::optional<V> get(const K& key) {
        std::unique_lock lock(mu_);
        auto mit = map_.find(key);
        if (mit == map_.end()) return std::nullopt;
        lru_.splice(lru_.begin(), lru_, mit->second.it);
        return mit->second.val;
    }

    void put(const K& key, const V& value) {
        std::unique_lock lock(mu_);
        auto mit = map_.find(key);
        if (mit != map_.end()) {
            mit->second.val = value;
            lru_.splice(lru_.begin(), lru_, mit->second.it);
            return;
        }
        while (map_.size() >= cap_) {
            map_.erase(lru_.back().first);
            lru_.pop_back();
        }
        lru_.emplace_front(key, Entry{value, lru_.begin()});
        map_[key] = Entry{value, lru_.begin()};
    }

    bool erase(const K& key) {
        std::unique_lock lock(mu_);
        auto mit = map_.find(key);
        if (mit == map_.end()) return false;
        lru_.erase(mit->second.it);
        map_.erase(mit);
        return true;
    }

    std::size_t size() const {
        std::shared_lock lock(mu_);
        return map_.size();
    }

private:
    struct Entry {
        V val;
        std::list<std::pair<K, Entry>>::iterator it;
    };
    std::size_t cap_;
    mutable std::shared_mutex mu_;
    std::list<std::pair<K, Entry>> lru_; // front = MRU
    std::unordered_map<K, Entry> map_;
};

int main() {
    LRUMap<int, std::string> cache(3);

    // Basic eviction order test
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");
    assert(cache.get(1) == "one");  // 1 is now MRU: order 1,3,2
    cache.put(4, "four");           // evicts 2 (LRU)
    assert(!cache.get(2).has_value());
    assert(cache.get(1) == "one");
    assert(cache.get(3) == "three");
    assert(cache.get(4) == "four");

    // Update existing key (acts as access, moves to MRU)
    cache.put(1, "ONE");
    assert(cache.get(1) == "ONE");
    // Order now: 1(MRU), 4, 3; next eviction should remove 3
    cache.put(5, "five");           // evicts 3
    assert(!cache.get(3).has_value());
    assert(cache.get(4) == "four");

    // Erase test
    assert(cache.erase(4));
    assert(!cache.get(4).has_value());
    assert(!cache.erase(99));  // non-existent key

    // Concurrent access test
    LRUMap<int, int> ccache(50);
    for (int i = 0; i < 50; ++i) ccache.put(i, i * 10);

    auto worker = [&ccache](int id) {
        for (int i = 0; i < 200; ++i) {
            int key = (id * 200 + i) % 100;
            ccache.put(key, key + id);
            ccache.get(key);
            if (i % 50 == 0) ccache.erase(key);
        }
    };

    std::thread t1(worker, 1), t2(worker, 2), t3(worker, 3), t4(worker, 4);
    t1.join(); t2.join(); t3.join(); t4.join();

    // Cache should still be valid after concurrent access
    assert(cocache.size() <= 50);

    return 0;
}
