// Thread-safe LRU cache (C++17) with unit tests.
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
    using Item = std::pair<K, V>;
    using ListIt = typename std::list<Item>::iterator;

    explicit LRUCache(std::size_t capacity) : cap_(capacity) {}

    LRUCache(const LRUCache&) = delete;
    LRUCache& operator=(const LRUCache&) = delete;

    // Returns the value and marks the key most-recently-used; nullopt on miss.
    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> guard(mu_);
        auto entry = map_.find(key);
        if (entry == map_.end()) return std::nullopt;
        items_.splice(items_.begin(), items_, entry->second);
        return entry->second->second;
    }

    // Inserts or updates; returns true if a new key was added.
    bool put(const K& key, const V& value) {
        std::lock_guard<std::mutex> guard(mu_);
        auto entry = map_.find(key);
        if (entry != map_.end()) {
            entry->second->second = value;
            items_.splice(items_.begin(), items_, entry->second);
            return false;
        }
        if (cap_ == 0) return false;
        items_.emplace_front(key, value);          // front == most recently used
        map_.emplace(key, items_.begin());
        if (items_.size() > cap_) {                // evict least recently used
            map_.erase(items_.back().first);
            items_.pop_back();
        }
        return true;
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> guard(mu_);
        auto entry = map_.find(key);
        if (entry == map_.end()) return false;
        items_.erase(entry->second);
        map_.erase(entry);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> guard(mu_);
        return items_.size();
    }

    std::size_t capacity() const { return cap_; }

private:
    mutable std::mutex mu_;
    std::size_t cap_;
    std::list<Item> items_;
    std::unordered_map<K, ListIt> map_;
};

static void testEvictionOrder() {
    LRUCache<int, std::string> c(2);
    assert(c.put(1, "one") && c.put(2, "two"));
    assert(c.get(1).value() == "one");   // key 1 becomes most recently used
    assert(c.put(3, "three"));           // key 2 is the LRU victim
    assert(!c.get(2).has_value());
    assert(c.get(1).value() == "one");
    assert(c.get(3).value() == "three");
    assert(c.size() == 2 && c.capacity() == 2);
}

static void testUpdateExistingKey() {
    LRUCache<int, int> c(2);
    c.put(1, 1);
    c.put(2, 2);
    assert(!c.put(1, 100));              // update, no new entry
    assert(c.size() == 2);
    assert(c.get(2).value() == 2);       // 2 is now the LRU entry
    assert(c.put(3, 3));                 // evicts 2, keeps updated 1
    assert(!c.get(2).has_value());
    assert(c.get(1).value() == 100);
}

static void testErase() {
    LRUCache<int, int> c(3);
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    assert(!c.erase(99));
    assert(c.erase(2) && !c.get(2).has_value());
    assert(!c.erase(2));
    assert(c.size() == 2);
    c.put(4, 4);                         // full at 3 entries: 1,3,4
    assert(c.size() == 3 && c.get(1).value() == 1);
    c.put(5, 5);                         // evicts 1 (least recently used)
    assert(!c.get(1).has_value());
    assert(c.size() == 3);

    LRUCache<int, int> zero(0);
    assert(!zero.put(1, 1) && zero.size() == 0);
    assert(!zero.get(1).has_value());
}

static void testConcurrentAccess() {
    constexpr std::size_t kThreads = 4, kIters = 4000, kKeys = 200;
    LRUCache<int, int> c(64);
    std::vector<std::thread> workers;
    workers.reserve(kThreads);
    for (std::size_t t = 0; t < kThreads; ++t) {
        workers.emplace_back([&c, t] {
            for (std::size_t i = 0; i < kIters; ++i) {
                const int key = static_cast<int>((t * 7 + i * 13) % kKeys);
                c.put(key, static_cast<int>(i));
                (void)c.get(key + 1);
                if ((i & 15) == 0) (void)c.erase(key);
                assert(c.size() <= c.capacity());
            }
        });
    }
    for (auto& w : workers) w.join();
    assert(c.size() <= c.capacity());
    assert(c.size() > 0);
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrentAccess();
    return 0;
}
