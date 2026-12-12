#include <cassert>
#include <cstddef>
#include <iostream>
#include <list>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>
#include <atomic>

// Thread-safe LRU cache: order_.front() is most recently used,
// order_.back() is the eviction candidate.
template <typename K, typename V>
class LruCache {
public:
    explicit LruCache(std::size_t capacity) : capacity_(capacity) {}

    bool get(const K& key, V& out) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        order_.splice(order_.begin(), order_, it->second);  // mark as MRU
        out = it->second->second;
        return true;
    }

    void put(const K& key, const V& value) {
        if (capacity_ == 0) return;
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it != index_.end()) {              // update in place
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        order_.emplace_front(key, value);
        index_.emplace(key, order_.begin());
        if (order_.size() > capacity_) {       // evict least recently used
            index_.erase(order_.back().first);
            order_.pop_back();
        }
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        order_.erase(it->second);
        index_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return index_.size();
    }

    std::size_t capacity() const { return capacity_; }

private:
    using EntryList = std::list<std::pair<K, V>>;
    mutable std::mutex mutex_;
    EntryList order_;
    std::unordered_map<K, typename EntryList::iterator> index_;
    std::size_t capacity_;
};

int main() {
    // --- eviction order: a get() refreshes recency, so b is evicted ---
    LruCache<int, std::string> c(3);
    std::string v;
    c.put(1, "one");
    c.put(2, "two");
    c.put(3, "three");
    assert(c.size() == 3);
    assert(c.get(1, v) && v == "one");   // 1 -> MRU, 2 -> LRU
    c.put(4, "four");                    // evicts 2
    assert(c.size() == 3);
    assert(!c.get(2, v));
    assert(c.get(1, v) && v == "one");
    assert(c.get(3, v) && v == "three");
    assert(c.get(4, v) && v == "four");
    c.put(5, "five");                    // evicts 3 (LRU)
    assert(!c.get(3, v));
    assert(c.size() == 3);

    // --- updating an existing key keeps size and refreshes recency ---
    LruCache<int, int> u(3);
    u.put(1, 10); u.put(2, 20); u.put(3, 30);
    u.put(1, 111);
    assert(u.size() == 3);
    assert(u.get(1, v.size() ? v : v) == false);  // int cache, use int below
    int iv = 0;
    assert(u.get(1, iv) && iv == 111);
    assert(u.get(2, iv) && iv == 20);             // 1 was refreshed
    u.put(4, 40);                                 // evicts 2
    assert(!u.get(2, iv));

    // --- erase ---
    LruCache<std::string, int> e(4);
    e.put("a", 1); e.put("b", 2); e.put("c", 3);
    assert(e.erase("b") == true);
    assert(e.size() == 2);
    assert(!e.get("b", iv));
    assert(e.erase("b") == false);
    e.put("d", 4); e.put("e", 5);   // size 4 -> 5 evicts "a"
    assert(e.size() == 4 && !e.get("a", iv) && e.get("c", iv));

    // --- degenerate capacity ---
    LruCache<int, int> z(0);
    z.put(1, 1);
    assert(z.size() == 0);

    // --- concurrent access from 4 threads ---
    LruCache<int, int> shared(64);
    std::atomic<long> hits{0};
    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t) {
        threads.emplace_back([&shared, &hits, t] {
            for (int i = 0; i < 5000; ++i) {
                const int key = t * 1000 + i;
                shared.put(key, key);
                int val = 0;
                if (shared.get(key, val)) {
                    assert(val == key);   // never a torn/mismatched value
                    ++hits;
                }
                if (i % 10 == 0) shared.erase(key);
                assert(shared.size() <= shared.capacity());
            }
        });
    }
    for (auto& th : threads) th.join();
    assert(hits.load() > 0);
    assert(shared.size() == shared.capacity());   // saturated by the end
    std::cout << "all tests passed (hits=" << hits.load() << ")\n";
    return 0;
}
