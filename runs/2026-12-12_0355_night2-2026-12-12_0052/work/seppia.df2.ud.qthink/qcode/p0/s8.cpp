// Thread-safe LRU cache (C++17) with unit tests. Build: g++ -std=c++17 -pthread lru_cache.cpp
#include <cassert>
#include <atomic>
#include <cstddef>
#include <iostream>
#include <list>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

namespace lru {

// Fixed-capacity least-recently-used cache; the front of the list is the MRU entry.
template <typename Key, typename Value>
class Cache {
  public:
    using List = std::list<std::pair<Key, Value>>;
    using Iterator = typename List::iterator;

    explicit Cache(std::size_t capacity) : capacity_(capacity) {}

    bool get(const Key& key, Value& out) {  // returns false on miss, promotes on hit
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        entries_.splice(entries_.begin(), entries_, it->second);
        out = it->second->second;
        return true;
    }

    void put(const Key& key, const Value& value) {
        if (capacity_ == 0) return;
        std::lock_guard<std::mutex> lock(mutex_);
        if (auto it = index_.find(key); it != index_.end()) {  // update in place
            it->second->second = value;
            entries_.splice(entries_.begin(), entries_, it->second);
            return;
        }
        if (entries_.size() == capacity_) {  // evict least recently used entry
            index_.erase(entries_.back().first);
            entries_.pop_back();
        }
        entries_.emplace_front(key, value);
        index_.emplace(key, entries_.begin());
    }

    bool erase(const Key& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        entries_.erase(it->second);
        index_.erase(it);
        return true;
    }

    bool contains(const Key& key) const {
        std::lock_guard<std::mutex> lock(mutex_);
        return index_.find(key) != index_.end();
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return index_.size();
    }

  private:
    std::size_t capacity_;
    mutable std::mutex mutex_;
    List entries_;  // front == most recently used, back == least recently used
    std::unordered_map<Key, Iterator> index_;
};

}  // namespace lru

namespace {

using IntCache = lru::Cache<int, std::string>;
constexpr std::size_t kConcCapacity = 64;
constexpr int kKeys = 200;

void test_basic_put_and_get() {
    IntCache c(2);
    std::string v;
    assert(c.size() == 0);
    assert(!c.get(1, v));
    c.put(1, "one");
    assert(c.get(1, v) && v == "one");
    assert(c.size() == 1 && c.contains(1));
}

void test_eviction_order() {
    IntCache c(3);
    std::string v;
    c.put(1, "a"); c.put(2, "b"); c.put(3, "c");
    assert(c.get(1, v) && v == "a");  // 1 becomes MRU, so 2 is now the LRU candidate
    c.put(4, "d");                    // evicts 2
    assert(!c.contains(2));
    assert(c.get(3, v) && v == "c");
    assert(c.get(4, v) && v == "d");
    assert(c.size() == 3);
    c.put(5, "e");                    // evicts 3
    assert(!c.contains(3));
    assert(c.contains(1) && c.contains(4) && c.contains(5) && c.size() == 3);
}

void test_update_existing_key() {
    IntCache c(2);
    std::string v;
    c.put(1, "one"); c.put(2, "two");
    c.put(1, "ONE");  // update: size unchanged, recency refreshed
    assert(c.size() == 2);
    assert(c.get(1, v) && v == "ONE");
    c.put(3, "three");  // 2 is the LRU entry and is evicted
    assert(!c.contains(2) && c.contains(1) && c.contains(3));
}

void test_erase() {
    IntCache c(3);
    std::string v;
    c.put(1, "a"); c.put(2, "b"); c.put(3, "c");
    assert(!c.erase(99));  // missing key
    assert(c.erase(2));
    assert(c.size() == 2 && !c.contains(2) && !c.get(2, v));
    assert(c.get(1, v) && v == "a");
    assert(c.get(3, v) && v == "c");
    c.put(2, "B");  // re-inserting an erased key works
    assert(c.size() == 3 && c.get(2, v) && v == "B");
}

void test_capacity_boundaries() {
    IntCache zero(0);
    std::string v;
    zero.put(1, "x");
    assert(zero.size() == 0 && !zero.get(1, v));
    IntCache one(1);
    one.put(1, "a"); one.put(2, "b");
    assert(one.size() == 1 && !one.contains(1) && one.contains(2));
    one.put(2, "B");
    assert(one.size() == 1 && one.get(2, v) && v == "B");
}

void test_concurrent_access() {
    IntCache c(kConcCapacity);
    std::atomic<int> hits{0};
    std::vector<std::thread> threads;
    threads.reserve(4);
    for (int t = 0; t < 4; ++t) {
        threads.emplace_back([&c, &hits, t] {
            std::mt19937 rng(0x9E37 + t);
            std::string sink;
            for (int i = 0; i < 20000; ++i) {
                const int key = static_cast<int>(rng() % kKeys);
                switch (rng() % 3) {
                    case 0: c.put(key, "v" + std::to_string(key)); break;
                    case 1: if (c.get(key, sink)) hits.fetch_add(1); break;
                    default: c.erase(key); break;
                }
            }
        });
    }
    for (auto& th : threads) th.join();
    assert(c.size() <= kConcCapacity);  // capacity never exceeded under contention
    for (int k = 0; k < kKeys; ++k) c.put(k, "v" + std::to_string(k));
    assert(c.size() == kConcCapacity);  // still correct after concurrent churn
    std::string v;
    for (int k = kKeys - static_cast<int>(kConcCapacity); k < kKeys; ++k)
        assert(c.get(k, v) && v == "v" + std::to_string(k));
    assert(!c.contains(kKeys - static_cast<int>(kConcCapacity) - 1));
}

}  // namespace

int main() {
    test_basic_put_and_get();
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_capacity_boundaries();
    test_concurrent_access();
    std::cout << "All LRU cache tests passed." << std::endl;
    return 0;
}
