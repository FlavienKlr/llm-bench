// Thread-safe LRU cache (C++17) with unit tests. Build: g++ -std=c++17 -pthread
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <optional>
#include <random>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename Key, typename Value>
class LRUCache {
public:
    using List = std::list<std::pair<Key, Value>>;
    using Size = std::size_t;

    explicit LRUCache(Size capacity) : capacity_(capacity) { assert(capacity > 0); }
    LRUCache(const LRUCache&) = delete;
    LRUCache& operator=(const LRUCache&) = delete;

    // Returns the value and marks the key most recently used.
    std::optional<Value> get(const Key& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto slot = index_.find(key);
        if (slot == index_.end()) return std::nullopt;
        items_.splice(items_.begin(), items_.l, slot->second);
        return Value(slot->second->second);
    }

    // Inserts or updates; evicts the least recently used entry when over capacity.
    void put(const Key& key, const Value& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (auto slot = index_.find(key); slot != index_.end()) {
            slot->second->second = value;
            items_.splice(items_.begin(), items_.l, slot->second);
            return;
        }
        items_.push_front({key, value});
        index_.emplace(key, items_.begin());
        while (index_.size() > capacity_) {
            index_.erase(items_.back().first);
            items_.pop_back();
        }
    }

    bool erase(const Key& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto slot = index_.find(key);
        if (slot == index_.end()) return false;
        items_.erase(slot->second);
        index_.erase(slot);
        return true;
    }

    Size size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return index_.size();
    }
    bool empty() const { return size() == 0; }

    // Keys ordered most -> least recently used (handy for tests).
    std::vector<Key> recencyOrder() const {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<Key> keys;
        keys.reserve(index_.size());
        for (const auto& item : items_) keys.push_back(item.first);
        return keys;
    }

private:
    Size capacity_;
    mutable std::mutex mutex_;
    List items_;  // front == most recently used
    std::unordered_map<Key, typename List::iterator> index_;
};

void testEvictionOrder() {
    LRUCache<int, std::string> cache(3);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");
    assert(cache.recencyOrder() == (std::vector<int>{3, 2, 1}));
    assert(cache.get(1).value() == "one");                 // 1 becomes MRU
    assert(cache.recencyOrder() == (std::vector<int>{1, 3, 2}));
    cache.put(4, "four");                                  // evicts LRU key 2
    assert(cache.recencyOrder() == (std::vector<int>{4, 1, 3}));
    assert(!cache.get(2).has_value());
    assert(cache.get(1).value() == "one");
    assert(cache.get(3).value() == "three");
    assert(cache.get(4).value() == "four");
    assert(cache.size() == 3);
}

void testUpdateExistingKey() {
    LRUCache<std::string, int> cache(2);
    cache.put("a", 1);
    cache.put("b", 2);
    cache.put("a", 10);                                    // update, no growth
    assert(cache.size() == 2);
    assert(cache.get("a").value() == 10);
    assert(cache.recencyOrder() == (std::vector<std::string>{"a", "b"}));
    cache.put("c", 3);                                     // evicts "b"
    assert(!cache.get("b").has_value());
    assert(cache.get("a").value() == 10 && cache.get("c").value() == 3);
    cache.put("c", 30);
    assert(cache.get("c").value() == 30 && cache.size() == 2);
}

void testErase() {
    LRUCache<int, int> cache(5);
    for (int i = 0; i < 5; ++i) cache.put(i, i * 10);
    assert(cache.erase(3));
    assert(!cache.get(3).has_value());
    assert(!cache.erase(3));                               // already gone
    assert(!cache.erase(99));                              // never present
    assert(cache.size() == 4);
    assert(cache.recencyOrder() == (std::vector<int>{4, 2, 1, 0}));
    cache.erase(0);
    cache.put(7, 70);
    cache.put(8, 80);
    assert(cache.size() == 5);
    assert(cache.recencyOrder() == (std::vector<int>{8, 7, 4, 2, 1}));
    cache.put(9, 90);                                      // evicts LRU key 1
    assert(!cache.get(1).has_value() && cache.get(9).value() == 90);
    for (int k : {9, 8, 7, 4, 2}) assert(cache.erase(k));
    assert(cache.empty() && cache.recencyOrder().empty());
}

void testTinyCapacity() {
    LRUCache<int, int> cache(1);
    cache.put(1, 1);
    cache.put(2, 2);
    assert(cache.size() == 1 && !cache.get(1).has_value() && cache.get(2).value() == 2);
}

void testConcurrentAccess() {
    constexpr std::size_t kThreads = 4, kCapacity = 128;
    constexpr int kOps = 20000;
    LRUCache<long, long> cache(kCapacity);
    std::vector<std::thread> workers;
    workers.reserve(kThreads);
    for (std::size_t t = 0; t < kThreads; ++t) {
        workers.emplace_back([&cache, t] {
            std::mt19937 rng(static_cast<unsigned>(t) * 7919u + 1u);
            for (int i = 0; i < kOps; ++i) {
                const long key = static_cast<long>(t) * 10000 + (i % 300);
                switch (rng() % 5) {
                    case 0: case 1: case 2: cache.put(key, i); break;
                    case 3: (void)cache.get(key); break;
                    default: (void)cache.erase(key); break;
                }
            }
        });
    }
    for (auto& w : workers) w.join();
    assert(cache.size() <= kCapacity);
    auto order = cache.recencyOrder();
    std::vector<long> sorted(order);
    std::sort(sorted.begin(), sorted.end());
    assert(std::unique(sorted.begin(), sorted.end()) == sorted.end());  // no duplicate keys
    assert(order.size() == cache.size());
    for (long v : order) assert(v >= 0 && v < static_cast<long>(kThreads) * 10000);
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testTinyCapacity();
    testConcurrentAccess();
    return 0;
}
