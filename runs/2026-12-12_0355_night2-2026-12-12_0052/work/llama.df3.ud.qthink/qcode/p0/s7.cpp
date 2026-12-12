#include <cassert>
#include <cstddef>
#include <cstdio>
#include <list>
#include <mutex>
#include <optional>
#include <random>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

// Thread-safe Least-Recently-Used cache; list front == most recently used.
template <typename Key, typename Value>
class LruCache {
  private:
    struct Entry {
        Key key;
        Value value;
    };

  public:
    using Index = std::unordered_map<Key, typename std::list<Entry>::iterator>;

    explicit LruCache(std::size_t capacity) : capacity_(capacity) {}

    LruCache(const LruCache&) = delete;
    LruCache& operator=(const LruCache&) = delete;

    // Returns a copy of the stored value; a hit refreshes recency.
    std::optional<Value> get(const Key& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = index_.find(key);
        if (it == index_.end()) return std::nullopt;
        entries_.splice(entries_.begin(), entries_, it->second);
        return it->second->value;
    }

    bool contains(const Key& key) { return get(key).has_value(); }

    // Inserts or updates; evicts least recently used entries to honour capacity_.
    void put(const Key& key, const Value& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (capacity_ == 0) return;
        if (auto it = index_.find(key); it != index_.end()) {
            it->second->value = value;
            entries_.splice(entries_.begin(), entries_, it->second);
            return;
        }
        while (entries_.size() >= capacity_) evictOldest();
        entries_.push_front(Entry{key, value});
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

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return index_.size();
    }

    std::size_t capacity() const { return capacity_; }

  private:
    void evictOldest() {  // caller holds mutex_; list back is the LRU entry
        index_.erase(entries_.back().key);
        entries_.pop_back();
    }

    mutable std::mutex mutex_;
    std::size_t capacity_;
    std::list<Entry> entries_;
    Index index_;
};

// ------------------------------ unit tests ------------------------------
void testEvictionOrder() {
    LruCache<std::string, int> cache(3);
    cache.put("a", 1);
    cache.put("b", 2);
    cache.put("c", 3);
    assert(cache.size() == 3 && cache.capacity() == 3);
    assert(cache.get("a") == 1);  // "a" becomes the most recently used
    cache.put("d", 4);            // "b" is the least recently used -> evicted
    assert(!cache.contains("b"));
    assert(cache.contains("a") && cache.contains("c") && cache.contains("d"));
    assert(cache.get("c") == 3);  // "c" refreshes, so "a" is now the oldest
    cache.put("e", 5);
    assert(!cache.contains("a"));
    assert(cache.contains("c") && cache.contains("d") && cache.contains("e"));
    assert(cache.size() == 3);
}

void testUpdateExistingKey() {
    LruCache<int, std::string> cache(2);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(1, "uno");          // update in place and refresh recency
    assert(cache.size() == 2);
    assert(cache.get(1) == "uno");
    cache.put(3, "tres");         // evicts 2, the oldest survivor
    assert(!cache.contains(2));
    assert(cache.get(1) == "uno" && cache.get(3) == "tres");
    assert(cache.size() == 2);
}

void testErase() {
    LruCache<int, int> cache(3);
    cache.put(1, 10);
    cache.put(2, 20);
    cache.put(3, 30);
    assert(cache.erase(2));
    assert(!cache.contains(2) && !cache.erase(2));
    assert(cache.size() == 2);
    cache.put(4, 40);             // a free slot exists: nothing is evicted
    assert(cache.contains(1) && cache.contains(3) && cache.contains(4));
    assert(cache.erase(1));
    cache.put(1, 11);             // reinsertion after erase
    assert(cache.get(1) == 11 && cache.size() == 3);
}

void testZeroCapacity() {
    LruCache<int, int> cache(0);
    cache.put(1, 1);
    assert(cache.size() == 0 && !cache.contains(1));
    cache.put(2, 2);
    assert(cache.size() == 0 && !cache.erase(1));
}

void testConcurrentDisjointKeys() {
    constexpr int kThreads = 4, kPerThread = 2000;
    const std::size_t total = std::size_t(kThreads) * kPerThread;
    LruCache<int, int> cache(total);
    std::vector<std::thread> workers;
    workers.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t)
        workers.emplace_back([&cache, t] {
            for (int i = 0; i < kPerThread; ++i) {
                const int key = t * kPerThread + i;
                cache.put(key, key * 2);
                if (i % 8 == 0) assert(cache.get(key) == key * 2);
            }
        });
    for (auto& w : workers) w.join();
    assert(cache.size() == total);
    for (int t = 0; t < kThreads; ++t)
        for (int i = 0; i < kPerThread; ++i)
            assert(cache.get(t * kPerThread + i) == (t * kPerThread + i) * 2);
}

void testConcurrentOverlappingKeys() {
    constexpr int kThreads = 4, kOps = 20000, kKeyspace = 200;
    constexpr std::size_t kCapacity = 64;
    LruCache<int, int> cache(kCapacity);  // stored values are writer thread ids
    std::vector<std::thread> workers;
    workers.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t)
        workers.emplace_back([&cache, t] {
            std::mt19937 rng(0x9e37u + static_cast<unsigned>(t) * 7919u);
            for (int i = 0; i < kOps; ++i) {
                const int key = static_cast<int>(rng() % kKeyspace);
                switch (rng() % 4) {
                    case 0: case 1: cache.put(key, t); break;
                    case 2: (void)cache.get(key); break;
                    default: (void)cache.erase(key); break;
                }
            }
        });
    for (auto& w : workers) w.join();
    assert(cache.size() <= kCapacity);
    for (int key = 0; key < kKeyspace; ++key)
        if (auto v = cache.get(key)) assert(*v >= 0 && *v < kThreads);
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testZeroCapacity();
    testConcurrentDisjointKeys();
    testConcurrentOverlappingKeys();
    std::printf("All LRU cache tests passed.\n");
    return 0;
}
