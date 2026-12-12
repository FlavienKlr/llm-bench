// Thread-safe LRU cache (C++17) with unit tests.
#include <atomic>
#include <cassert>
#include <cstddef>
#include <iostream>
#include <list>
#include <mutex>
#include <optional>
#include <random>
#include <shared_mutex>
#include <stdexcept>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Entries live in a doubly linked list ordered by recency (front = most
// recently used, back = least recently used); a hash map points from keys to
// list iterators, so every operation is O(1).  A std::shared_mutex guards both
// containers -- `get` mutates the recency order, so it takes the write lock.
template <typename Key, typename Value>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {
        if (capacity_ == 0) throw std::invalid_argument("LRUCache: capacity must be > 0");
    }
    LRUCache(const LRUCache&) = delete;
    LRUCache& operator=(const LRUCache&) = delete;

    // Returns the value if present and marks the entry most recently used.
    std::optional<Value> get(const Key& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        items_.splice(items_.begin(), items_, it->second);
        return it->second->second;
    }

    bool contains(const Key& key) const {  // read-only: a shared lock suffices
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return map_.find(key) != map_.end();
    }

    // Inserts or updates an entry, evicting the least recently used entry when
    // full.  Returns true iff an eviction happened.
    bool put(const Key& key, const Value& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        if (auto it = map_.find(key); it != map_.end()) {  // update in place
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return false;
        }
        const bool evicted = items_.size() >= capacity_;
        if (evicted) {
            map_.erase(items_.back().first);
            items_.pop_back();
        }
        items_.emplace_front(key, value);
        map_.emplace(key, items_.begin());
        return evicted;
    }

    // Removes a key; returns true iff the key was present.
    bool erase(const Key& key) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return map_.size();
    }
    std::size_t capacity() const { return capacity_; }

    // Test helper: keys ordered most -> least recently used.
    std::vector<Key> recency_order() const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        std::vector<Key> keys;
        keys.reserve(items_.size());
        for (const auto& entry : items_) keys.push_back(entry.first);
        return keys;
    }

private:
    using Entry = std::pair<Key, Value>;
    std::list<Entry> items_;
    std::unordered_map<Key, typename std::list<Entry>::iterator> map_;
    mutable std::shared_mutex mutex_;
    const std::size_t capacity_;
};

namespace {

void test_get_and_miss() {
    LRUCache<std::string, std::string> cache(3);
    assert(cache.capacity() == 3 && cache.size() == 0);
    assert(!cache.get("missing").has_value());
    assert(!cache.put("a", "alpha"));
    assert(cache.size() == 1 && cache.contains("a"));
    assert(cache.get("a").value_or("") == "alpha");
}

void test_eviction_order() {
    LRUCache<char, int> cache(3);
    cache.put('a', 1); cache.put('b', 2); cache.put('c', 3);
    assert((cache.recency_order() == std::vector<char>{'c', 'b', 'a'}));
    cache.get('a');  // 'a' becomes the most recently used
    assert((cache.recency_order() == std::vector<char>{'a', 'c', 'b'}));
    assert(cache.put('d', 4));  // full -> evict LRU 'b'
    assert(cache.size() == 3 && !cache.contains('b'));
    assert((cache.recency_order() == std::vector<char>{'d', 'a', 'c'}));
}

void test_update_existing_key() {
    LRUCache<int, int> cache(3);
    cache.put(1, 10); cache.put(2, 20);
    assert(!cache.put(1, 11));  // update: no new entry, no eviction
    assert(cache.size() == 2 && cache.get(1).value() == 11);
    assert((cache.recency_order() == std::vector<int>{1, 2}));  // recency refreshed
    cache.put(3, 30);
    assert(cache.put(4, 40));  // now full: evict LRU '2'
    assert(cache.contains(1) && cache.contains(3) && cache.contains(4));
    assert(!cache.contains(2));
}

void test_erase() {
    LRUCache<int, int> cache(3);
    cache.put(1, 1); cache.put(2, 2); cache.put(3, 3);
    assert(cache.erase(2) && !cache.erase(2) && cache.size() == 2);
    assert(!cache.contains(2) && (cache.recency_order() == std::vector<int>{3, 1}));
    assert(!cache.put(4, 4));  // erased slot reused: no eviction
    assert(cache.put(5, 5));   // full again: evict LRU '1'
    assert(!cache.contains(1) && cache.size() == 3);
    assert(cache.get(3).value() == 3 && cache.get(4).value() == 4 && cache.get(5).value() == 5);
}

void test_capacity_one() {
    LRUCache<int, int> cache(1);
    assert(!cache.put(1, 1) && cache.put(2, 2));
    assert(!cache.contains(1) && cache.size() == 1);
    assert(!cache.put(2, 9));
    assert(cache.get(2).value() == 9);
}

void test_zero_capacity_throws() {
    bool threw = false;
    try { LRUCache<int, int> zero(0); } catch (const std::invalid_argument&) { threw = true; }
    assert(threw);
}

void test_concurrent_access() {
    constexpr std::size_t kCapacity = 64, kKeys = 200, kOps = 20000;
    LRUCache<std::size_t, std::size_t> cache(kCapacity);
    std::atomic<long long> hits{0}, misses{0}, evictions{0}, erases{0};

    auto worker = [&](std::size_t id) {
        std::mt19937 rng(1234567u + id);
        std::uniform_int_distribution<std::size_t> keyDist(0, kKeys - 1);
        for (std::size_t i = 0; i < kOps; ++i) {
            const std::size_t k = keyDist(rng), roll = rng() % 100;
            if (roll < 50) {
                auto v = cache.get(k);
                assert(!v.has_value() || v.value() == k * 3);  // invariant: value == 3 * key
                if (v.has_value()) ++hits; else ++misses;
            } else if (roll < 95) {
                if (cache.put(k, k * 3)) ++evictions;
            } else if (cache.erase(k)) ++erases;
        }
    };

    std::vector<std::thread> threads;
    for (std::size_t t = 0; t < 4; ++t) threads.emplace_back(worker, t);
    for (std::thread& t : threads) t.join();

    assert(cache.size() <= kCapacity);  // capacity never exceeded under contention
    std::cout << "concurrent: " << hits << " hits, " << misses << " misses, "
              << evictions << " evictions, " << erases << " erases, final size "
              << cache.size() << '\n';
}

}  // namespace

int main() {
    test_get_and_miss();
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_capacity_one();
    test_zero_capacity_throws();
    test_concurrent_access();
    std::cout << "all LRU cache tests passed\n";
    return 0;
}
