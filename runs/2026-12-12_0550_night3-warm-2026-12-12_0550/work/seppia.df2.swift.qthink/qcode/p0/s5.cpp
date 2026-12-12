#include <cassert>
#include <cstddef>
#include <iostream>
#include <list>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Thread-safe LRU cache: front of list == most recently used, back == eviction candidate.
template <typename K, typename V>
class LruCache {
  public:
    using Item = std::pair<K, V>;
    using ListIt = typename std::list<Item>::iterator;

    explicit LruCache(std::size_t capacity) : cap_(capacity) {}

    bool get(const K& key, V& out) {
        std::unique_lock<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.splice(items_.begin(), items_, it->second.second);  // mark MRU
        out = it->second.first;
        return true;
    }

    bool touch(const K& key) {  // recency update without value copy-out
        V tmp{};
        return get(key, tmp);
    }

    std::optional<V> peek(const K& key) const {
        std::unique_lock<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        return it->second.first;
    }

    bool contains(const K& key) const { return peek(key).has_value(); }

    void put(const K& key, const V& value) {
        if (cap_ == 0) return;
        std::unique_lock<std::mutex> lock(mu_);
        if (auto it = map_.find(key); it != map_.end()) {
            it->second.first = value;                              // update in place
            items_.splice(items_.begin(), items_, it->second.second);
            return;
        }
        items_.push_front(Item(key, value));
        map_.emplace(key, std::pair<V, ListIt>(value, items_.begin()));
        if (map_.size() > cap_) {                                  // evict LRU
            const Item& victim = items_.back();
            map_.erase(victim.first);
            items_.pop_back();
        }
    }

    bool erase(const K& key) {
        std::unique_lock<std::mutex> lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second.second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::unique_lock<std::mutex> lock(mu_);
        return map_.size();
    }

    std::vector<K> keys() const {  // MRU-first snapshot (for tests)
        std::unique_lock<std::mutex> lock(mu_);
        std::vector<K> out;
        out.reserve(items_.size());
        for (const Item& it : items_) out.push_back(it.first);
        return out;
    }

  private:
    const std::size_t cap_;
    std::list<Item> items_;
    std::unordered_map<K, std::pair<V, ListIt>> map_;
    mutable std::mutex mu_;
};

static void testEvictionOrder() {
    LruCache<int, std::string> c(3);
    c.put(1, "one"); c.put(2, "two"); c.put(3, "three");
    assert(c.keys() == std::vector<int>({3, 2, 1}));
    c.touch(1);                    // 1 becomes MRU -> LRU is 2
    c.put(4, "four");              // evicts 2
    assert(c.keys() == std::vector<int>({4, 3, 1}));
    assert(!c.contains(2) && c.size() == 3);
    c.touch(3);                    // LRU is now 1
    c.put(5, "five");
    assert(c.keys() == std::vector<int>({5, 4, 3}));
    assert(!c.contains(1));
    // capacity 1 and 0 edge cases
    LruCache<int, int> one(1);
    one.put(1, 1); one.put(2, 2);
    assert(one.size() == 1 && !one.contains(1) && one.contains(2));
    LruCache<int, int> zero(0);
    zero.put(9, 9);
    assert(zero.size() == 0 && !zero.contains(9));
}

static void testUpdateExistingKey() {
    LruCache<int, int> c(2);
    c.put(1, 10); c.put(2, 20);
    c.put(1, 99);                       // update, no growth
    assert(c.size() == 2);
    int v = 0;
    assert(c.get(1, v) && v == 99);
    assert(c.keys() == std::vector<int>({1, 2}));
    c.put(3, 30);                       // 2 is LRU now -> evicted, not 1
    assert(c.size() == 2 && !c.contains(2) && c.contains(1) && c.contains(3));
    assert(c.keys() == std::vector<int>({3, 1}));
}

static void testErase() {
    LruCache<std::string, int> c(4);
    c.put("a", 1); c.put("b", 2); c.put("c", 3);
    assert(c.erase("b") && !c.erase("b") && !c.erase("zzz"));
    assert(c.size() == 2 && !c.contains("b"));
    c.put("d", 4); c.put("e", 5);
    assert(c.size() == 4 && c.contains("a") && c.contains("c"));
    assert(c.keys() == std::vector<std::string>({"e", "d", "c", "a"}));
    c.erase("a");
    c.put("a", 100);                    // re-insert after erase
    assert(c.contains("a") && c.keys().front() == "a");
    int v = -1;
    assert(!c.get("missing", v));
}

static void testConcurrent() {
    constexpr std::size_t kCap = 64, kThreads = 4, kOps = 20000, kKeys = 200;
    LruCache<int, int> c(kCap);
    std::vector<std::thread> workers;
    for (std::size_t t = 0; t < kThreads; ++t) {
        workers.emplace_back([&c, t] {
            for (std::size_t i = 0; i < kOps; ++i) {
                int key = static_cast<int>((t * 7919u + i * 31u + i / 13u) % kKeys);
                switch (i % 5) {
                    case 0: c.put(key, static_cast<int>(i)); break;
                    case 1: { int v; (void)c.get(key, v); } break;
                    case 2: (void)c.contains(key); break;
                    case 3: (void)c.erase(key); break;
                    default: assert(c.keys().size() == c.size()); break;
                }
            }
        });
    }
    for (auto& w : workers) w.join();
    assert(c.size() <= kCap);
    assert(c.keys().size() == c.size());
    int out = 0;
    for (int k = 0; k < static_cast<int>(kKeys); ++k) (void)c.get(k, out);
    assert(c.size() <= kCap);
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrent();
    std::cout << "all LRU cache tests passed\n";
    return 0;
}
