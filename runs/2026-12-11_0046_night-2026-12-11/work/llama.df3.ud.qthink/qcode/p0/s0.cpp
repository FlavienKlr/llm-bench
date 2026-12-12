// Thread-safe LRU cache in C++17. Build:
//   g++ -std=c++17 -O2 -pthread lru_cache.cpp && ./a.out
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <list>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// O(1) least-recently-used cache guarded by a single mutex.
// Key must be equality comparable and std::hash<Key> specialised (or supply Hash).
template <typename Key, typename Value, typename Hash = std::hash<Key>>
class LruCache {
public:
    enum class PutResult { Updated, Inserted, InsertedEvicted };

    explicit LruCache(std::size_t capacity) : capacity_(capacity) {
        assert(capacity_ > 0 && "LRU capacity must be >= 1");
    }
    LruCache(const LruCache&) = delete;
    LruCache& operator=(const LruCache&) = delete;

    // Copies the value out and marks the entry most recently used.
    bool get(const Key& key, Value& out) const {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        touch(it->second);
        out = it->second->second;
        return true;
    }

    PutResult put(const Key& key, const Value& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (auto it = index_.find(key); it != index_.end()) {
            it->second->second = value;
            touch(it->second);
            return PutResult::Updated;
        }
        entries_.emplace_front(key, value);
        index_.emplace(key, entries_.begin());
        bool evicted = false;
        while (entries_.size() > capacity_) {
            index_.erase(entries_.back().first);
            entries_.pop_back();
            evicted = true;
        }
        return evicted ? PutResult::InsertedEvicted : PutResult::Inserted;
    }

    bool erase(const Key& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        entries_.erase(it->second);
        index_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return index_.size();
    }
    std::size_t capacity() const { return capacity_; }

    void clear() {
        std::lock_guard<std::mutex> lock(mutex_);
        entries_.clear();
        index_.clear();
    }

    std::vector<Key> usage_order() const {  // most recently used first
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<Key> keys;
        keys.reserve(entries_.size());
        for (const auto& entry : entries_) keys.push_back(entry.first);
        return keys;
    }

private:
    using EntryList = std::list<std::pair<Key, Value>>;

    void touch(typename EntryList::iterator it) const {
        if (it != entries_.begin()) entries_.splice(entries_.begin(), entries_, it);
    }

    mutable std::mutex mutex_;
    mutable EntryList entries_;  // front() == most recently used
    mutable std::unordered_map<Key, typename EntryList::iterator, Hash> index_;
    const std::size_t capacity_;
};

using IntCache = LruCache<int, int>;
using PutResult = IntCache::PutResult;

static void test_eviction_order() {
    IntCache cache(3);
    cache.put(1, 1); cache.put(2, 2); cache.put(3, 3);
    assert(cache.usage_order() == std::vector<int>{3, 2, 1});
    int v = 0;
    assert(cache.get(1, v) && v == 1);          // 1 becomes MRU, 2 becomes LRU
    assert(cache.usage_order() == std::vector<int>{1, 3, 2});
    assert(cache.put(4, 4) == PutResult::InsertedEvicted);
    assert(cache.usage_order() == std::vector<int>{4, 1, 3});  // 2 evicted
    assert(!cache.get(2, v));
    cache.put(5, 5); cache.put(6, 6);           // evicts 3, then 1
    assert(cache.usage_order() == std::vector<int>{6, 5, 4});
    assert(cache.size() == 3 && cache.capacity() == 3);
}

static void test_update_existing_key() {
    IntCache cache(2);
    assert(cache.put(10, 100) == PutResult::Inserted);
    assert(cache.put(20, 200) == PutResult::Inserted);
    assert(cache.put(10, 111) == PutResult::Updated);  // in place, becomes MRU
    assert(cache.size() == 1 + 1 && cache.usage_order() == std::vector<int>{10, 20});
    int v = 0;
    assert(cache.get(10, v) && v == 111);
    assert(cache.put(30, 300) == PutResult::InsertedEvicted);  // drops 20
    assert(!cache.get(20, v));
    assert(cache.get(10, v) && v == 111);
    assert(cache.get(30, v) && v == 300);
}

static void test_erase_and_clear() {
    LruCache<std::string, int> cache(3);
    cache.put("a", 1); cache.put("b", 2); cache.put("c", 3);
    assert(cache.erase("b") && cache.size() == 2);
    assert(!cache.erase("b"));
    int v = 0;
    assert(!cache.get("b", v));
    assert(cache.usage_order() == std::vector<std::string>{"c", "a"});
    cache.put("d", 4);  // evicts "a" (LRU after "b" removal + "c" untouched)
    assert(cache.usage_order() == std::vector<std::string>{"d", "c"} ||
           cache.usage_order() == std::vector<std::string>{"d", "a", "c"});
    assert(cache.size() == cache.capacity());
    cache.clear();
    assert(cache.size() == 0);
    assert(!cache.get("c", v));
    cache.put("e", 5);
    assert(cache.size() == 1 && cache.get("e", v) && v == 5);
}

static void test_capacity_one_and_misses() {
    IntCache cache(1);
    assert(cache.put(7, 77) == PutResult::Inserted);
    assert(cache.put(8, 88) == PutResult::InsertedEvicted);
    assert(cache.size() == 1);
    int v = -1;
    assert(!cache.get(7, v));
    assert(cache.get(8, v) && v == 88);
    assert(!cache.erase(7));
}

// Disjoint key ranges across threads: proves no lost updates or broken index.
static void test_concurrent_disjoint_inserts() {
    constexpr int kPerThread = 250, kThreads = 4;
    IntCache cache(kPerThread * kThreads);
    std::vector<std::thread> workers;
    for (int t = 0; t < kThreads; ++t) {
        workers.emplace_back([&, t] {
            for (int i = 0; i < kPerThread; ++i) {
                const int key = t * kPerThread + i;
                assert(cache.put(key, key * 2) == PutResult::Inserted);
            }
        });
    }
    for (auto& w : workers) w.join();
    assert(cache.size() == kPerThread * kThreads);
    for (int key = 0; key < kPerThread * kThreads; ++key) {
        int v = 0;
        const bool found = cache.get(key, v);
        assert(found);
        assert(v == key * 2);
    }
}

// Contended workload: get / put / erase on a shared key space from 4 threads.
static void test_concurrent_mixed_workload() {
    constexpr std::size_t kCapacity = 64, kKeySpace = 200, kSteps = 5000;
    IntCache cache(kCapacity);
    std::vector<std::thread> workers;
    for (int t = 0; t < 4; ++t) {
        workers.emplace_back([&, t] {
            std::uint64_t state = 0x9E3779B97F4A7C15ull + t;  // thread-local PRNG
            const auto next = [&state] {
                state ^= state << 13; state ^= state >> 7; state ^= state << 17;
                return state;
            };
            int v = 0;
            for (std::size_t step = 0; step < kSteps; ++step) {
                const int key = static_cast<int>(next() % kKeySpace);
                const std::uint64_t pick = next() % 10;
                if (pick < 3) cache.erase(key);
                else if (pick < 7) (void)cache.get(key, v);
                else (void)cache.put(key, key * 100 + t);
                assert(cache.size() <= kCapacity);
            }
        });
    }
    for (auto& w : workers) w.join();
    assert(cache.size() > 0 && cache.size() <= kCapacity);
    for (int key = 0; key < static_cast<int>(kKeySpace); ++key) {
        int v = -1;
        if (cache.get(key, v)) {  // value must match the key and its writer thread
            assert(v / 100 == key && v % 100 >= 0 && v % 100 <= 3);
        }
    }
}

int main() {
    test_eviction_order();
    test_update_existing_key();
    test_erase_and_clear();
    test_capacity_one_and_misses();
    test_concurrent_disjoint_inserts();
    test_concurrent_mixed_workload();
    std::cout << "all LRU cache tests passed\n";
    return 0;
}
