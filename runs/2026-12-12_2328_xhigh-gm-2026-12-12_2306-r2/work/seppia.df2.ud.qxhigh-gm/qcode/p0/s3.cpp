#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

// Thread-safe LRU cache. A std::list holds entries most-recently-used first;
// an unordered_map maps keys to list iterators. Every public method holds the
// mutex for its entire body, so all operations are linearizable.
template <typename K, typename V>
class LruCache {
public:
    explicit LruCache(std::size_t capacity) : capacity_(capacity) {
        assert(capacity > 0);  // cache must hold at least one entry
    }
    LruCache(const LruCache&) = delete;
    LruCache& operator=(const LruCache&) = delete;

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        entries_.splice(entries_.begin(), entries_, it->second);
        return it->second->second;
    }

    bool contains(const K& key) const {
        std::lock_guard<std::mutex> lock(mu_);
        return map_.find(key) != map_.end();
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mu_);
        if (auto it = map_.find(key); it != map_.end()) {  // update existing
            it->second->second = value;
            entries_.splice(entries_.begin(), entries_, it->second);
            return;
        }
        if (entries_.size() == capacity_) {  // evict least recently used
            auto lru = entries_.end();
            --lru;
            map_.erase(lru->first);
            entries_.erase(lru);
        }
        entries_.emplace_front(key, value);
        map_.emplace(key, entries_.begin());
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        entries_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mu_);
        return map_.size();
    }

    // Keys ordered most-recently-used first (testing aid).
    std::vector<K> order() const {
        std::lock_guard<std::mutex> lock(mu_);
        std::vector<K> out;
        out.reserve(entries_.size());
        for (const auto& e : entries_) out.push_back(e.first);
        return out;
    }

private:
    using List = std::list<std::pair<K, V>>;  // front == MRU, back == LRU
    std::size_t capacity_;
    mutable std::mutex mu_;
    List entries_;
    std::unordered_map<K, typename List::iterator> map_;
};

static void testEvictionOrder() {
    LruCache<int, std::string> cache(2);
    cache.put(1, "one");
    cache.put(2, "two");
    assert(cache.get(1).value() == "one");  // refreshes 1, makes 2 the LRU
    cache.put(3, "three");                  // must evict 2
    assert(!cache.contains(2));
    assert(cache.contains(1) && cache.contains(3));
    assert(cache.size() == 2);
    assert((cache.order() == std::vector<int>({3, 1})));
}

static void testUpdateExistingKey() {
    LruCache<std::string, int> cache(3);
    cache.put("a", 1);
    cache.put("b", 2);
    cache.put("a", 11);                     // update, not insert
    assert(cache.size() == 2);
    assert(cache.get("a").value() == 11);
    cache.put("c", 3);
    cache.put("d", 4);                      // full -> evicts "b"
    assert(!cache.contains("b"));
    assert(cache.contains("a") && cache.contains("c") && cache.contains("d"));
    assert((cache.order() == std::vector<std::string>({"d", "c", "a"})));
}

static void testErase() {
    LruCache<int, int> cache(4);
    for (int i = 0; i < 4; ++i) cache.put(i, i * i);
    assert(cache.get(3).value() == 9);
    assert(cache.erase(2));
    assert(!cache.contains(2));
    assert(!cache.erase(2));                // second erase of same key fails
    assert(cache.size() == 3);
    cache.put(4, 16);                       // fills up without evicting
    assert(cache.size() == 4);
    assert(cache.contains(0) && cache.contains(1));
}

static void testCapacityOne() {
    LruCache<int, int> cache(1);
    cache.put(1, 1);
    cache.put(2, 2);                        // evicts 1
    assert(cache.size() == 1 && !cache.contains(1));
    assert(cache.get(2).value() == 2);
    cache.put(2, 22);                       // update at capacity is fine
    assert(cache.get(2).value() == 22);
}

static void testConcurrentAccess() {
    constexpr int kCapacity = 64, kThreads = 4, kOps = 5000, kKeys = 200;
    LruCache<int, int> cache(kCapacity);

    std::vector<std::thread> threads;
    threads.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t) {
        threads.emplace_back([&cache, t]() {
            for (int i = 0; i < kOps; ++i) {
                int key = (t * 31 + i) % kKeys;
                switch (i % 5) {
                    case 0:
                    case 1:  cache.put(key, key + t); break;
                    case 2:  cache.get(key); break;
                    case 3:  cache.contains(key); break;
                    default: cache.erase(key); break;
                }
            }
        });
    }
    for (auto& th : threads) th.join();     // join = happens-before edge

    // Size never exceeded capacity despite interleaved puts/erases.
    assert(cache.size() <= static_cast<std::size_t>(kCapacity));

    // After the concurrent phase, the cache behaves like a correct LRU.
    for (int key = 0; key < kKeys; ++key) cache.put(key, key);
    assert(cache.size() == static_cast<std::size_t>(kCapacity));
    std::vector<int> expected;              // MRU first: 199 down to 136
    for (int key = kKeys - 1; key >= kKeys - kCapacity; --key)
        expected.push_back(key);
    assert((cache.order() == expected));
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testCapacityOne();
    testConcurrentAccess();
    return 0;
}
