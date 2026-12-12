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

// A fixed-capacity LRU cache. Front of the intrusive list is the most
// recently used entry, the back is the eviction candidate.
template <typename Key, typename Value>
class LruCache {
public:
    explicit LruCache(std::size_t capacity) : capacity_(capacity) {}

    // Returns false on miss, true (with out filled) on hit; a hit refreshes recency.
    bool get(const Key& key, Value& out) {
        std::lock_guard<std::mutex> guard(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        entries_.splice(entries_.begin(), entries_, it->second);
        out = it->second->second;
        return true;
    }

    std::optional<Value> get(const Key& key) {
        Value value{};
        if (!get(key, value)) return std::nullopt;
        return value;
    }

    bool contains(const Key& key) {
        std::lock_guard<std::mutex> guard(mutex_);
        return map_.find(key) != map_.end();  // does not disturb recency
    }

    void put(const Key& key, const Value& value) {
        std::lock_guard<std::mutex> guard(mutex_);
        if (capacity_ == 0) return;
        auto it = map_.find(key);
        if (it != map_.end()) {  // update existing key in place, mark MRU
            it->second->second = value;
            entries_.splice(entries_.begin(), entries_, it->second);
            return;
        }
        if (entries_.size() >= capacity_) {  // evict least recently used
            map_.erase(entries_.back().first);
            entries_.pop_back();
        }
        entries_.emplace_front(key, value);
        map_.emplace(key, entries_.begin());
    }

    bool erase(const Key& key) {
        std::lock_guard<std::mutex> guard(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        entries_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> guard(mutex_);
        return map_.size();
    }

    std::vector<Key> order() const {  // most-recently-used first
        std::lock_guard<std::mutex> guard(mutex_);
        std::vector<Key> out;
        out.reserve(entries_.size());
        for (const auto& entry : entries_) out.push_back(entry.first);
        return out;
    }

private:
    using List = std::list<std::pair<Key, Value>>;
    mutable std::mutex mutex_;
    std::size_t capacity_;
    List entries_;
    std::unordered_map<Key, List::iterator> map_;
};

static void testEvictionOrder() {
    LruCache<int, int> cache(3);
    cache.put(1, 1);
    cache.put(2, 2);
    cache.put(3, 3);
    assert((cache.order() == std::vector<int>{3, 2, 1}));
    assert(cache.get(1).value_or(-1) == 1);            // 1 becomes MRU
    assert((cache.order() == std::vector<int>{1, 3, 2}));
    cache.put(4, 4);                                   // evicts 2
    assert(!cache.contains(2) && cache.contains(1));
    assert((cache.order() == std::vector<int>{4, 1, 3}));
    cache.put(3, 30);                                  // update refreshes recency
    assert((cache.order() == std::vector<int>{3, 4, 1}));
    cache.put(5, 5);                                   // evicts 1
    assert(!cache.contains(1) && cache.size() == 3);
}

static void testUpdateExistingKey() {
    LruCache<std::string, int> cache(2);
    cache.put("a", 1);
    cache.put("b", 2);
    cache.put("a", 11);                                // no growth, no eviction
    assert(cache.size() == 2);
    assert(cache.get("a").value_or(0) == 11);
    assert(cache.get("b").value_or(0) == 2);
    assert((cache.order() == std::vector<std::string>{"a", "b"}));
}

static void testErase() {
    LruCache<int, int> cache(2);
    cache.put(1, 1);
    cache.put(2, 2);
    cache.put(3, 3);                                   // evicts 1
    assert(!cache.contains(1) && cache.contains(2));
    assert(cache.erase(3) && !cache.contains(3));
    assert(!cache.erase(3));                           // double erase is a no-op
    assert(cache.size() == 1);
    cache.put(4, 4);                                   // room freed by erase
    assert(cache.contains(4) && cache.contains(2) && cache.size() == 2);
    assert((cache.order() == std::vector<int>{4, 2}));
    LruCache<int, int> zero(0);
    zero.put(1, 1);
    assert(zero.size() == 0);
}

static void testConcurrentAccess() {
    constexpr std::size_t kCapacity = 64;
    constexpr int kThreads = 4, kOps = 20000, kKeys = 300;
    LruCache<int, int> cache(kCapacity);
    std::vector<std::thread> threads;
    threads.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t) {
        threads.emplace_back([&cache, t] {
            std::mt19937 rng(0xC0FFEEu + static_cast<unsigned>(t));
            for (int i = 0; i < kOps; ++i) {
                const int key = static_cast<int>(rng() % kKeys);
                switch (rng() % 3) {
                    case 0: cache.put(key, key * 2); break;
                    case 1: {
                        auto v = cache.get(key);
                        assert(!v || *v == key * 2);
                        break;
                    }
                    default: cache.erase(key); break;
                }
                assert(cache.size() <= kCapacity);
            }
        });
    }
    for (auto& th : threads) th.join();
    assert(cache.size() == kCapacity);                 // kKeys > kCapacity
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrentAccess();
    return 0;
}
