#include <cassert>
#include <cstddef>
#include <cstdio>
#include <list>
#include <mutex>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Thread-safe LRU cache: std::list holds entries MRU-first, unordered_map indexes them.
template <typename K, typename V>
class LruCache {
public:
    explicit LruCache(std::size_t capacity) : capacity_(capacity) {
        if (capacity == 0) throw std::invalid_argument("capacity must be > 0");
    }
    LruCache(const LruCache&) = delete;
    LruCache& operator=(const LruCache&) = delete;

    // Returns the value on hit and marks the entry most-recently-used.
    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return std::nullopt;
        entries_.splice(entries_.begin(), entries_, it->second);
        return it->second->second;
    }

    // Inserts or updates; evicts the least-recently-used entry if over capacity.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(mu_);
        if (auto it = index_.find(key); it != index_.end()) {
            it->second->second = value;
            entries_.splice(entries_.begin(), entries_, it->second);
            return;
        }
        entries_.emplace_front(key, value);
        index_.emplace(key, entries_.begin());
        if (entries_.size() > capacity_) {
            auto lru = std::prev(entries_.end());
            index_.erase(lru->first);
            entries_.pop_back();
        }
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        entries_.erase(it->second);
        index_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mu_);
        return entries_.size();
    }

    std::vector<K> keysMostRecentFirst() const {
        std::lock_guard<std::mutex> lock(mu_);
        std::vector<K> out;
        out.reserve(entries_.size());
        for (const auto& e : entries_) out.push_back(e.first);
        return out;
    }

private:
    mutable std::mutex mu_;
    std::list<std::pair<K, V>> entries_;
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> index_;
    std::size_t capacity_;
};

static void testEvictionOrder() {
    LruCache<std::string, int> c(3);
    c.put("a", 1); c.put("b", 2); c.put("c", 3);
    assert(c.size() == 3);
    assert(c.get("a").value_or(-1) == 1);           // 'a' becomes MRU, order a,c,b
    c.put("d", 4);                                   // evicts 'b' (LRU)
    assert(!c.get("b").has_value());
    assert(c.keysMostRecentFirst() ==
           std::vector<std::string>({"d", "a", "c"}));
    assert(c.get("c").value_or(-1) == 3);           // c is now LRU
    c.put("e", 5);
    assert(!c.get("c").has_value() && c.get("e").has_value());
    LruCache<int, int> one(1);
    one.put(1, 10); one.put(2, 20);
    assert(!one.get(1).has_value() && one.get(2).value_or(0) == 20);
}

static void testUpdateExistingKey() {
    LruCache<int, std::string> c(2);
    c.put(1, "one"); c.put(2, "two");
    c.put(1, "ONE");                                 // update: no eviction, becomes MRU
    assert(c.size() == 2);
    assert(c.get(1).value_or("") == "ONE");
    assert(c.keysMostRecentFirst() == std::vector<int>({1, 2}));
    c.put(3, "three");                               // evicts 2
    assert(!c.get(2).has_value() && c.get(3).has_value());
    assert(c.size() == 2 && c.get(1).value_or("") == "ONE");
}

static void testErase() {
    LruCache<int, int> c(3);
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    assert(!c.erase(99));
    assert(c.erase(2) && c.size() == 2);
    assert(!c.get(2).has_value());
    assert(c.keysMostRecentFirst() == std::vector<int>({3, 1}));
    c.put(2, 20);                                    // re-insert after erase
    assert(c.get(2).value_or(0) == 20 && c.size() == 3);
    c.put(4, 4);                                     // evicts LRU (1)
    assert(!c.get(1).has_value() && c.size() == 3);
}

static void testConcurrentAccess() {
    constexpr std::size_t kCapacity = 50, kKeys = 40, kIters = 5000;
    LruCache<int, int> c(kCapacity);
    std::vector<std::thread> workers;
    workers.reserve(4);
    for (std::size_t t = 0; t < 4; ++t) {
        workers.emplace_back([&c, t] {
            std::mt19937 rng(1000 + t);
            for (std::size_t i = 0; i < kIters; ++i) {
                const int key = static_cast<int>(rng() % kKeys);
                switch (rng() % 4) {
                    case 0: case 1: c.put(key, key * 10 + static_cast<int>(t)); break;
                    case 2: c.get(key); break;
                    default:    c.erase(key); break;
                }
                assert(c.size() <= kCapacity);
            }
        });
    }
    for (auto& w : workers) w.join();

    assert(c.size() <= kCapacity);
    const auto keys = c.keysMostRecentFirst();
    assert(keys.size() == c.size());
    std::unordered_map<int, int> seen;
    for (const int k : keys) {
        assert(seen.emplace(k, 1).second);           // no duplicate keys in index
        const auto v = c.get(k);
        assert(v.has_value());
        assert(v.value_or(-1) / 10 == k);            // value intact, not torn
        assert(v.value_or(-1) % 10 < 4);             // written by a known thread
    }
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrentAccess();
    std::printf("All LRU cache tests passed.\n");
    return 0;
}
