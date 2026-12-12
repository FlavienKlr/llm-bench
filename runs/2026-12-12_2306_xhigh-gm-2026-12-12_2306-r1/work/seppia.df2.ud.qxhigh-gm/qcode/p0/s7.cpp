// Thread-safe LRU cache template (C++17) with unit tests.
#include <cassert>
#include <cstddef>
#include <iostream>
#include <list>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>
#include <atomic>

template <typename K, typename V>
class LruCache {
public:
    explicit LruCache(std::size_t capacity) : capacity_(capacity) {
        if (capacity == 0) throw std::invalid_argument("capacity must be >= 1");
    }

    LruCache(const LruCache&) = delete;
    LruCache& operator=(const LruCache&) = delete;

    // Returns true and fills `out` when the key is present; refreshes recency.
    bool get(const K& key, V& out) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        items_.splice(items_.begin(), items_, it->second);  // move node to MRU end
        out = it->second->second;
        return true;
    }

    // Presence check without affecting recency.
    bool contains(const K& key) {
        std::lock_guard<std::mutex> lk(mu_);
        return index_.find(key) != index_.end();
    }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lk(mu_);
        if (auto it = index_.find(key); it != index_.end()) {  // update in place
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        if (items_.size() == capacity_) {  // evict least recently used (back)
            index_.erase(items_.back().first);
            items_.pop_back();
        }
        items_.push_front(std::make_pair(key, value));
        index_.emplace(key, items_.begin());
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        items_.erase(it->second);
        index_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lk(mu_);
        return index_.size();
    }
    std::size_t capacity() const { return capacity_; }

    // Keys ordered least -> most recently used (diagnostics and tests).
    std::vector<K> keysLruToMru() const {
        std::lock_guard<std::mutex> lk(mu_);
        std::vector<K> out;
        out.reserve(items_.size());
        for (const auto& kv : items_) out.push_back(kv.first);
        return out;
    }

    // Internal consistency check used by the tests.
    bool invariantsHold() const {
        std::lock_guard<std::mutex> lk(mu_);
        if (index_.size() != items_.size()) return false;
        if (items_.size() > capacity_) return false;
        for (const auto& kv : items_) {
            auto it = index_.find(kv.first);
            if (it == index_.end() || it->second != std::find_if(items_.begin(), items_.end(),
                    [&](const std::pair<K, V>& p) { return p.first == kv.first; })) return false;
        }
        return true;
    }

private:
    mutable std::mutex mu_;
    std::list<std::pair<K, V>> items_;  // front = MRU, back = LRU
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> index_;
    std::size_t capacity_;
};

static void testEvictionOrder() {
    LruCache<int, int> c(3);
    int v = -1;
    assert(c.capacity() == 3 && c.size() == 0);
    assert(!c.get(42, v));
    c.put(1, 100); c.put(2, 200); c.put(3, 300);
    assert(c.size() == 3 && c.invariantsHold());
    assert(c.get(1, v) && v == 100);                 // 1 becomes MRU: LRU is now 2
    const auto order = c.keysLruToMru();
    assert((order == std::vector<int>{2, 3, 1}));
    c.put(4, 400);                                   // evicts 2
    assert(!c.contains(2) && c.size() == 3);
    assert(c.get(3, v) && v == 300);
    assert(c.get(1, v) && v == 100);
    assert(c.get(4, v) && v == 400);
    assert((c.keysLruToMru() == std::vector<int>{3, 1, 4}));
    LruCache<int, int> single(1);                    // boundary: capacity 1
    single.put(7, 70); single.put(8, 80);
    assert(single.size() == 1 && !single.contains(7) && single.contains(8));
    assert(single.invariantsHold());
    bool threw = false;
    try { LruCache<int, int> bad(0); } catch (const std::invalid_argument&) { threw = true; }
    assert(threw);
    std::cout << "eviction order: ok\n";
}

static void testUpdateExistingKey() {
    LruCache<std::string, int> c(2);
    int v = 0;
    c.put("a", 1); c.put("b", 2);
    c.put("a", 11);                                  // update, must not evict
    assert(c.size() == 2 && c.invariantsHold());
    assert(c.get("a", v) && v == 11);
    c.put("c", 3);                                   // "a" was MRU, so "b" goes
    assert(!c.contains("b") && c.contains("a") && c.contains("c"));
    assert((c.keysLruToMru() == std::vector<std::string>{"a", "c"}));
    assert(c.invariantsHold());
    std::cout << "updates: ok\n";
}

static void testErase() {
    LruCache<int, int> c(3);
    int v = 0;
    c.put(1, 1); c.put(2, 2); c.put(3, 3);
    assert(!c.erase(99));
    assert(c.erase(2) && !c.erase(2));
    assert(c.size() == 2 && (c.keysLruToMru() == std::vector<int>{1, 3}));
    c.put(4, 4);                                     // slot was freed by erase
    assert(c.size() == 3 && c.contains(1) && c.contains(3) && c.contains(4));
    assert(c.get(3, v) && v == 3 && c.get(1, v) && v == 1);
    assert(c.erase(1) && !c.get(1, v) && c.invariantsHold());
    std::cout << "erase: ok\n";
}

static void testConcurrentAccess() {
    constexpr std::size_t kKeys = 500;
    constexpr int kIters = 20000;
    LruCache<int, int> cache(64);
    std::atomic<int> mismatches{0};
    std::atomic<int> hits{0};
    auto worker = [&](int id) {
        for (int i = 0; i < kIters; ++i) {
            const int k = (id * 7919 + i * 31) % static_cast<int>(kKeys);
            switch (i % 3) {
                case 0: cache.put(k, k * 7); break;
                case 1: { int got = -1;
                          if (cache.get(k, got)) {
                              hits.fetch_add(1, std::memory_order_relaxed);
                              if (got != k * 7) mismatches.fetch_add(1);
                          } break; }
                default: cache.erase(k); break;
            }
        }
    };
    std::thread t1(worker, 0), t2(worker, 1), t3(worker, 2), t4(worker, 3);
    t1.join(); t2.join(); t3.join(); t4.join();
    assert(mismatches.load() == 0 && hits.load() > 0);
    assert(cache.size() <= cache.capacity() && cache.invariantsHold());
    int got = 0;
    for (int k : cache.keysLruToMru()) {
        assert(cache.get(k, got) && got == k * 7);
        assert(cache.contains(k));
    }
    std::cout << "concurrent (4 threads): ok, hits=" << hits.load() << "\n";
}

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrentAccess();
    std::cout << "all tests passed\n";
    return 0;
}
