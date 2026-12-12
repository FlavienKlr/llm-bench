#include <cassert>
#include <cstdio>
#include <list>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Thread-safe LRU cache. order_ holds entries with the most recently used at
// the front; index_ maps key -> iterator into order_, giving O(1) get/put/erase.
template <typename K, typename V>
class LruCache {
public:
    explicit LruCache(std::size_t capacity) : capacity_(capacity) {}
    LruCache(const LruCache&) = delete;
    LruCache& operator=(const LruCache&) = delete;

    // Returns a pointer to the cached value, or nullptr on a miss.
    // A hit refreshes the entry. The pointer is only valid until the next call.
    const V* get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return nullptr;
        order_.splice(order_.begin(), order_, it->second);  // mark as MRU
        return &it->second->second;
    }

    // Inserts or updates. Returns true if a new entry was added.
    bool put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (capacity_ == 0) return false;  // a zero-capacity cache stores nothing
        auto it = index_.find(key);
        if (it != index_.end()) {
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return false;
        }
        if (index_.size() >= capacity_) {  // evict the least recently used
            index_.erase(order_.back().first);
            order_.pop_back();
        }
        order_.emplace_front(key, value);
        index_.emplace(key, order_.begin());
        return true;
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        order_.erase(it->second);
        index_.erase(it);
        return true;
    }

    bool contains(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        return index_.find(key) != index_.end();
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return index_.size();
    }
    std::size_t capacity() const { return capacity_; }

    // Cached keys, most recently used first.
    std::vector<K> keys() const {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<K> out;
        out.reserve(order_.size());
        for (const auto& node : order_) out.push_back(node.first);
        return out;
    }

    // Verifies that both containers agree (sanity check under concurrency).
    bool consistent() const {
        std::lock_guard<std::mutex> lock(mutex_);
        if (order_.size() != index_.size()) return false;
        for (auto it = order_.begin(); it != order_.end(); ++it) {
            auto m = index_.find(it->first);
            if (m == index_.end() || m->second != it) return false;
        }
        return true;
    }

private:
    const std::size_t capacity_;
    mutable std::mutex mutex_;
    std::list<std::pair<K, V>> order_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> index_;
};

static void test_basic() {
    LruCache<int, std::string> c(3);
    assert(c.capacity() == 3 && c.size() == 0);
    assert(c.get(42) == nullptr);
    c.put(1, "one");
    c.put(2, "two");
    assert(c.size() == 2);
    assert(*c.get(1) == "one" && *c.get(2) == "two");
    assert(c.keys() == std::vector<int>({2, 1}));
}

static void test_eviction_order() {
    LruCache<int, int> c(3);
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    assert(c.get(1) != nullptr);  // 2 becomes the least recently used
    c.put(4, 4);                  // must evict 2, not 1
    assert(c.size() == 3);
    assert(!c.contains(2));
    assert(c.contains(1) && c.contains(3) && c.contains(4));
    assert(c.keys() == std::vector<int>({4, 1, 3}));
    c.put(5, 5);                  // now 3 is LRU
    assert(!c.contains(3) && c.contains(5));
}

static void test_update_existing_key() {
    LruCache<int, std::string> c(2);
    c.put(1, "a"); c.put(2, "b");
    assert(c.put(1, "A") == false);      // update, not insert
    assert(c.size() == 2);
    assert(*c.get(1) == "A");
    assert(c.contains(2));
    c.put(3, "c");                       // 1 was refreshed, so 2 is evicted
    assert(!c.contains(2) && c.contains(1) && c.contains(3));
}

static void test_erase() {
    LruCache<int, int> c(3);
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    assert(c.erase(2) == true);
    assert(c.erase(2) == false);
    assert(c.size() == 2 && !c.contains(2));
    c.put(4, 4);                         // 3 is now LRU and gets evicted
    assert(!c.contains(3) && c.contains(1) && c.contains(4));
    assert(c.erase(1) && c.erase(4));
    assert(c.size() == 0 && c.keys().empty());
}

static void test_zero_capacity() {
    LruCache<int, int> c(0);
    c.put(1, 1); c.put(2, 2);
    assert(c.size() == 0);
    assert(c.get(1) == nullptr && !c.contains(1));
    assert(c.erase(1) == false);
}

static void test_concurrent_unique_keys() {
    constexpr int kThreads = 4, kEach = 250;
    constexpr std::size_t kCap = 500;    // 1000 distinct keys, so 500 must remain
    LruCache<long long, long long> c(kCap);
    std::vector<std::thread> pool;
    for (int t = 0; t < kThreads; ++t)
        pool.emplace_back([&c, t] {
            for (int i = 0; i < kEach; ++i) c.put(t * 1000LL + i, i);
        });
    for (auto& th : pool) th.join();
    assert(c.size() == kCap);
    assert(c.keys().size() == kCap);
    assert(c.consistent());
}

static void test_concurrent_mixed() {
    constexpr int kThreads = 4, kOps = 20000;
    LruCache<long long, long long> c(300);
    std::vector<std::thread> pool;
    for (int t = 0; t < kThreads; ++t) {
        pool.emplace_back([&c, t] {
            std::mt19937 rng(1234u + t * 7919u);
            for (int i = 0; i < kOps; ++i) {
                const long long key = t * 100000LL + (i % 2000);
                switch (rng() % 4) {
                    case 0: case 1: c.put(key, i); break;
                    case 2: (void)c.get(key); break;
                    default: (void)c.erase(key); break;
                }
            }
        });
    }
    for (auto& th : pool) th.join();
    assert(c.size() <= 300);
    assert(c.size() == c.keys().size());
    assert(c.consistent());
}

int main() {
    test_basic();
    test_eviction_order();
    test_update_existing_key();
    test_erase();
    test_zero_capacity();
    test_concurrent_unique_keys();
    test_concurrent_mixed();
    std::printf("all tests passed\n");
    return 0;
}
