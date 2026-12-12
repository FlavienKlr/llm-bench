#include <cassert>
#include <cstddef>
#include <iostream>
#include <list>
#include <mutex>
#include <optional>
#include <random>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Thread-safe LRU cache. order_.front() is the most recently used entry,
// order_.back() is the next eviction candidate. Every public method locks.
template <typename K, typename V>
class LruCache {
  public:
    explicit LruCache(std::size_t capacity) : capacity_(capacity) { assert(capacity_ > 0); }

    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> guard(mutex_);
        if (auto found = index_.find(key); found != index_.end()) {
            found->second->second = value;                        // update in place
            order_.splice(order_.begin(), order_, found->second); // mark most recent
            return;
        }
        if (order_.size() >= capacity_) {                         // capacity eviction
            index_.erase(order_.back().first);
            order_.pop_back();
        }
        order_.emplace_front(key, value);
        index_.emplace(key, order_.begin());
    }

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> guard(mutex_);
        auto found = index_.find(key);
        if (found == index_.end()) return std::nullopt;
        order_.splice(order_.begin(), order_, found->second);     // refresh recency
        return found->second->second;
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> guard(mutex_);
        auto found = index_.find(key);
        if (found == index_.end()) return false;
        order_.erase(found->second);
        index_.erase(found);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> guard(mutex_);
        return index_.size();
    }

    std::vector<K> keysByRecency() const {  // most recently used first
        std::lock_guard<std::mutex> guard(mutex_);
        std::vector<K> keys;
        keys.reserve(order_.size());
        for (const auto& node : order_) keys.push_back(node.first);
        return keys;
    }

    bool invariantsHold() {  // map/list agreement, checked by the tests
        std::lock_guard<std::mutex> guard(mutex_);
        if (index_.size() != order_.size() || order_.size() > capacity_) return false;
        for (auto it = order_.begin(); it != order_.end(); ++it) {
            auto found = index_.find(it->first);
            if (found == index_.end() || found->second != it) return false;
        }
        return true;
    }

  private:
    using Node = std::pair<K, V>;
    mutable std::mutex mutex_;
    const std::size_t capacity_;
    std::list<Node> order_;
    std::unordered_map<K, typename std::list<Node>::iterator> index_;
};

namespace {

void testEvictionOrder() {
    LruCache<int, int> cache(3);
    cache.put(1, 100);
    cache.put(2, 200);
    cache.put(3, 300);
    cache.get(1);            // 1 becomes newest, so 2 is the LRU victim
    cache.put(4, 400);       // evicts 2
    assert(cache.size() == 3);
    assert(cache.invariantsHold());
    assert((cache.keysByRecency() == std::vector<int>{4, 1, 3}));
    assert(!cache.get(2).has_value());
    assert(cache.get(3).value() == 300);
    assert(cache.get(4).value() == 400);
    assert(cache.get(1).value() == 100);   // order now 1,4,3
    cache.put(5, 500);                     // evicts 3
    assert((cache.keysByRecency() == std::vector<int>{5, 1, 4}));
    assert(!cache.get(3).has_value());
    assert(cache.get(5).value() == 500);

    LruCache<int, int> tiny(1);
    tiny.put(7, 1);
    tiny.put(8, 2);
    assert(tiny.size() == 1 && !tiny.get(7).has_value() && tiny.get(8).value() == 2);
}

void testUpdateExistingKey() {
    LruCache<std::string, int> cache(2);
    cache.put("a", 1);
    cache.put("b", 2);
    cache.put("a", 11);                    // update only, no eviction
    assert(cache.size() == 2);
    assert(cache.get("a").value() == 11);
    cache.put("c", 3);                     // evicts "b"
    assert(!cache.get("b").has_value());
    assert(cache.get("a").value() == 11 && cache.get("c").value() == 3);
    assert((cache.keysByRecency() == std::vector<std::string>{"c", "a"}));
    assert(cache.invariantsHold());
}

void testErase() {
    LruCache<int, int> cache(3);
    cache.put(1, 1);
    cache.put(2, 2);
    cache.put(3, 3);
    assert(cache.erase(2) && cache.size() == 2);
    assert(!cache.get(2).has_value());
    assert(!cache.erase(2));               // second erase reports absence
    assert((cache.keysByRecency() == std::vector<int>{1, 3}));
    cache.put(2, 22);                      // re-insert after erase
    cache.put(4, 4);                       // evicts LRU 3
    assert(cache.get(2).value() == 22 && cache.get(1).value() == 1 && cache.get(4).value() == 4);
    assert(!cache.get(3).has_value() && cache.size() == 3);
    assert(cache.invariantsHold());
}

void testConcurrentAccess() {
    constexpr std::size_t kCapacity = 64;
    constexpr int kThreads = 4;
    constexpr int kOps = 5000;
    LruCache<int, int> cache(kCapacity);
    std::vector<std::thread> workers;
    workers.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t) {
        workers.emplace_back([&cache, t] {
            std::mt19937 rng(static_cast<unsigned>(t) * 7919u + 1u);
            std::uniform_int_distribution<int> keyGen(0, 200);
            std::uniform_int_distribution<int> opGen(0, 3);
            for (int i = 0; i < kOps; ++i) {
                const int k = keyGen(rng);
                switch (opGen(rng)) {
                    case 0: case 1: cache.put(k, k * 1000 + t); break;
                    case 2: (void)cache.get(k); break;
                    default: (void)cache.erase(k); break;
                }
            }
        });
    }
    for (auto& worker : workers) worker.join();
    assert(cache.size() <= kCapacity && cache.size() >= 0);
    assert(cache.invariantsHold());
}

}  // namespace

int main() {
    testEvictionOrder();
    testUpdateExistingKey();
    testErase();
    testConcurrentAccess();
    std::cout << "all LRU cache tests passed\n";
    return 0;
}
