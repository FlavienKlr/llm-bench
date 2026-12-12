#include <cassert>
#include <cstddef>
#include <iostream>
#include <list>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Thread-safe LRU cache. items_ front = most recently used, back = eviction victim.
template <typename K, typename V>
class LRUCache {
  public:
    using Item = std::pair<K, V>;
    using Entry = std::pair<V, typename std::list<Item>::iterator>;

    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lk(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return std::nullopt;
        items_.splice(items_.begin(), items_, it->second.second);  // promote
        return it->second.first;
    }

    void put(const K& key, const V& value) {
        if (capacity_ == 0) return;
        std::lock_guard<std::mutex> lk(mutex_);
        if (auto it = index_.find(key); it != index_.end()) {  // update in place
            it->second.first = value;
            items_.splice(items_.begin(), items_, it->second.second);
            return;
        }
        if (index_.size() >= capacity_) {  // evict least recently used
            index_.erase(items_.back().first);
            items_.pop_back();
        }
        items_.emplace_front(key, value);
        index_.emplace(key, Entry{value, items_.begin()});
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lk(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        items_.erase(it->second.second);
        index_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lk(mutex_);
        return index_.size();
    }

    std::vector<K> order() const {  // most recently used first
        std::lock_guard<std::mutex> lk(mutex_);
        std::vector<K> out;
        out.reserve(items_.size());
        for (const Item& kv : items_) out.push_back(kv.first);
        return out;
    }

  private:
    const std::size_t capacity_;
    std::list<Item> items_;
    std::unordered_map<K, Entry> index_;
    mutable std::mutex mutex_;
};

static void testEvictionOrder() {
    LRUCache<int, int> c(3);
    c.put(1, 10); c.put(2, 20); c.put(3, 30);
    assert(c.order() == std::vector<int>({3, 2, 1}));
    assert(c.get(1).value() == 10);                       // hit promotes key 1
    assert(c.order() == std::vector<int>({1, 3, 2}));
    assert(!c.get(99).has_value());
    c.put(4, 40);                                         // evicts LRU key 2
    assert(c.order() == std::vector<int>({4, 1, 3}));
    assert(!c.get(2).has_value() && c.size() == 3);
}

static void testUpdateExistingKey() {
    LRUCache<int, std::string> c(2);
    c.put(1, "a"); c.put(2, "b");
    c.put(1, "A");                                        // update: no eviction
    assert(c.size() == 2 && c.order() == std::vector<int>({1, 2}));
    assert(c.get(1).value() == "A" && c.get(2).value() == "b");
    c.put(3, "c");                                        // key 2 is LRU -> gone
    assert(c.order() == std::vector<int>({3, 1}));
    assert(!c.get(2).has_value());
}

static void testErase() {
    LRUCache<int, int> c(3);
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    assert(c.erase(2) && !c.erase(2));
    assert(c.size() == 2 && !c.get(2).has_value());
    c.put(4, 4); c.put(5, 5);                             // eviction now drops key 1
    assert(c.order() == std::vector<int>({5, 4, 3}));
    assert(!c.get(1).has_value() && c.get(3).value() == 3 && c.get(5).value() == 5);
    LRUCache<int, int> zero(0);
    zero.put(1, 1);
    assert(zero.size() == 0 && !zero.get(1).has_value());
}

static void testConcurrentAccess() {
    constexpr int kThreads = 4, kOps = 20000;
    LRUCache<int, int> hot(64);                           // evictions race with access
    std::vector<std::thread> workers;
    for (int t = 0; t < kThreads; ++t)
        workers.emplace_back([&hot, t] {
            for (int i = 0; i < kOps; ++i) {
                int key = (t * 617 + i * 7) % 200;
                switch (i % 3) {
                    case 0: hot.put(key, key); break;
                    case 1: (void)hot.get(key); break;
                    default: (void)hot.erase(key); break;
                }
            }
        });
    for (auto& w : workers) w.join();
    assert(hot.size() <= 64);

    LRUCache<int, int> split(kThreads * 1000);            // disjoint ranges: no lost writes
    workers.clear();
    for (int t = 0; t < kThreads; ++t)
        workers.emplace_back([&split, t] {
            for (int i = 0; i < 1000; ++i) split.put(t * 1000 + i, t);
            for (int i = 0; i < 1000; ++i) assert(split.get(t * 1000 + i).value() == t);
        });
    for (auto& w : workers) w.join();
    assert(split.size() == kThreads * 1000);
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrentAccess();
    std::cout << "all tests passed\n";
    return 0;
}
