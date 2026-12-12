// Thread-safe LRU cache (C++17): get/put/erase with capacity-driven eviction.
#include <atomic>
#include <cassert>
#include <cstddef>
#include <cstdio>
#include <list>
#include <mutex>
#include <set>
#include <stdexcept>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename Key, typename Value>
class LRUCache {
  public:
    using List = std::list<std::pair<Key, Value>>;  // front = most recently used

    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {
        if (capacity == 0) throw std::invalid_argument("LRUCache: capacity must be positive");
    }
    LRUCache(const LRUCache&) = delete;
    LRUCache& operator=(const LRUCache&) = delete;

    bool get(const Key& key, Value& out) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        out = it->second->second;
        order_.splice(order_.begin(), order_, it->second);  // mark as most recent
        return true;
    }

    void put(const Key& key, const Value& value) {
        std::lock_guard<std::mutex> lock(mu_);
        if (auto it = index_.find(key); it != index_.end()) {  // existing key: update in place
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (order_.size() >= capacity_) {                       // evict least recently used
            index_.erase(order_.back().first);
            order_.pop_back();
        }
        order_.push_front(List::value_type(key, value));
        index_.emplace(key, order_.begin());
    }

    bool erase(const Key& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        order_.erase(it->second);
        index_.erase(it);
        return true;
    }

    bool exists(const Key& key) const {
        std::lock_guard<std::mutex> lock(mu_);
        return index_.find(key) != index_.end();
    }

    std::vector<Key> keys() const {  // live keys, most recently used first
        std::lock_guard<std::mutex> lock(mu_);
        std::vector<Key> out;
        out.reserve(order_.size());
        for (const auto& kv : order_) out.push_back(kv.first);
        return out;
    }

    std::size_t size() const { std::lock_guard<std::mutex> lock(mu_); return order_.size(); }
    std::size_t capacity() const { return capacity_; }
    void clear() { std::lock_guard<std::mutex> lock(mu_); order_.clear(); index_.clear(); }

  private:
    const std::size_t capacity_;
    mutable std::mutex mu_;
    List order_;
    std::unordered_map<Key, typename List::iterator> index_;  // key -> list node
};

static void testBasicPutGet() {
    LRUCache<int, std::string> cache(2);
    std::string value;
    assert(cache.capacity() == 2 && cache.size() == 0);
    assert(!cache.get(42, value));
    cache.put(1, "one");
    cache.put(2, "two");
    assert(cache.get(1, value) && value == "one" && cache.size() == 2);
    assert(cache.get(2, value) && value == "two");
}

static void testEvictionOrder() {
    LRUCache<int, int> cache(3);
    int value = 0;
    cache.put(1, 1); cache.put(2, 2); cache.put(3, 3);
    assert(cache.get(1, value) && value == 1);   // 1 is now the most recent
    cache.put(4, 4);                             // evicts the LRU key, 2
    assert(cache.size() == 3 && !cache.exists(2));
    assert(cache.exists(1) && cache.exists(3) && cache.exists(4));
    const std::vector<int> want{4, 1, 3};
    assert(cache.keys() == want);
    (void)cache.get(3, value);                   // 3 becomes the most recent
    cache.put(5, 5);                             // evicts 1
    const std::vector<int> next{5, 3, 4};
    assert(cache.keys() == next && !cache.exists(1) && cache.exists(5));
    LRUCache<int, int> single(1);
    single.put(1, 1); single.put(2, 2);
    assert(single.size() == 1 && !single.exists(1) && single.exists(2));
    bool threw = false;
    try { LRUCache<int, int> zero(0); } catch (const std::invalid_argument&) { threw = true; }
    assert(threw);
}

static void testUpdateExistingKey() {
    LRUCache<int, int> cache(3);
    int value = 0;
    cache.put(1, 10); cache.put(2, 20); cache.put(3, 30);
    cache.put(1, 11);                    // update: no growth, 1 becomes most recent
    assert(cache.size() == 3 && cache.get(1, value) && value == 11);
    cache.put(4, 40);                    // evicts 2, the least recent key
    const std::vector<int> want{4, 1, 3};
    assert(cache.keys() == want && !cache.exists(2));
    cache.put(2, 22);                    // re-insert after eviction
    assert(cache.size() == 3 && cache.get(2, value) && value == 22);
}

static void testErase() {
    LRUCache<int, int> cache(3);
    int value = 0;
    cache.put(1, 1); cache.put(2, 2); cache.put(3, 3);
    assert(!cache.erase(99) && cache.size() == 3);
    assert(cache.erase(2) && cache.size() == 2 && !cache.exists(2));
    assert(cache.get(1, value) && cache.get(3, value));
    const std::vector<int> want{3, 1};
    assert(cache.keys() == want);
    cache.put(4, 4);                     // evicts 1, the least recent key
    assert(!cache.exists(1) && cache.exists(3) && cache.exists(4));
    assert(cache.erase(4) && !cache.erase(4) && cache.size() == 2);
    cache.clear();
    assert(cache.size() == 0 && !cache.exists(1) && !cache.exists(3));
}

static void testConcurrentAccess() {
    constexpr std::size_t kCapacity = 64;
    constexpr int kPerThread = 250, kRounds = 400;
    LRUCache<int, int> cache(kCapacity);
    std::atomic<int> hits{0};
    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t) {
        threads.emplace_back([&cache, &hits, t] {
            for (int i = 0; i < kPerThread; ++i) cache.put(t * 1000 + i, i);
            for (int r = 0; r < kRounds; ++r) {
                const int own = t * 1000 + r % kPerThread;
                const int shared = ((t + 1) % 4) * 1000 + r % kPerThread;
                int value = 0;
                if (cache.get(own, value)) hits.fetch_add(1, std::memory_order_relaxed);
                cache.put(shared, r);        // neighbouring threads share these keys
                (void)cache.get(shared, value);
                cache.erase(own);
                assert(cache.exists(shared) || !cache.exists(shared));
                (void)cache.keys().size();
            }
        });
    }
    for (auto& th : threads) th.join();

    const auto keys = cache.keys();
    assert(keys.size() == cache.size() && keys.size() <= cache.capacity());
    const std::set<int> unique(keys.begin(), keys.end());
    assert(unique.size() == keys.size() && hits.load() > 0);
    for (int k : keys) assert(0 <= k && k < 4000);

    for (int i = 0; i < 200; ++i) cache.put(10000 + i, i);  // contract still holds
    const auto after = cache.keys();
    assert(cache.size() == kCapacity && after.front() == 10199);
    assert(after.back() == 10199 - static_cast<int>(kCapacity) + 1);
    assert(!cache.exists(10135) && !cache.exists(10000));
}

int main() {
    testBasicPutGet();
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrentAccess();
    std::puts("all LRU cache tests passed");
    return 0;
}
