// Thread-safe LRU cache (C++17) with unit tests.
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <list>
#include <mutex>
#include <optional>
#include <random>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>
#include <iostream>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        items_.splice(items_.begin(), items_, it->second);  // hit -> most recent
        return it->second->second;
    }

    void put(const K& key, const V& value) {
        if (capacity_ == 0) return;
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = value;
            items_.splice(items_.begin(), items_, it->second);
            return;
        }
        if (items_.size() == capacity_) {  // evict least recently used (back)
            map_.erase(items_.back().first);
            items_.pop_back();
        }
        items_.emplace_front(key, value);
        map_[key] = items_.begin();
    }

    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mtx_);
        return map_.size();
    }

    std::size_t capacity() const { return capacity_; }

    std::vector<K> keys() const {  // diagnostics: MRU -> LRU order
        std::lock_guard<std::mutex> lock(mtx_);
        std::vector<K> out;
        out.reserve(items_.size());
        for (const auto& kv : items_) out.push_back(kv.first);
        return out;
    }

private:
    mutable std::mutex mtx_;
    std::size_t capacity_;
    std::list<std::pair<K, V>> items_;  // front = most recently used
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
};

template <typename C>
void testEvictionOrderAndUpdates() {
    C c(3);
    c.put("a", 1);
    c.put("b", 2);
    c.put("c", 3);
    assert(c.get("a").value() == 1);          // touch a -> b becomes LRU
    assert(c.keys() == std::vector<std::string>{"a", "c", "b"});
    c.put("d", 4);                            // evicts b
    assert(!c.get("b").has_value());
    assert(c.keys() == std::vector<std::string>{"d", "a", "c"});

    c.put("a", 11);                           // update existing key, no growth
    assert(c.size() == 3);
    assert(c.get("a").value() == 11);
    assert(c.keys() == std::vector<std::string>{"a", "c", "d"});
    c.put("e", 5);
    c.put("f", 6);                            // evicts c then d
    assert(c.size() == 3);
    assert(!c.get("c").has_value() && !c.get("d").has_value());
    assert(c.get("a").value() == 11 && c.get("e").value() == 5 && c.get("f").value() == 6);
}

template <typename C>
void testEraseAndCapacityEdge() {
    C c(2);
    assert(!c.get("x").has_value());
    assert(!c.erase("x"));                    // erase missing key
    c.put("x", 1);
    c.put("y", 2);
    assert(c.erase("x") && !c.erase("x"));
    assert(c.size() == 1 && c.get("y").value() == 2);
    c.put("p", 1);
    c.put("q", 2);
    c.put("r", 3);                            // exact overflow, keeps newest 2
    assert(c.size() == 2 && c.keys() == std::vector<std::string>{"r", "q"});

    C zero(0);
    zero.put("k", 1);
    assert(zero.size() == 0 && !zero.get("k").has_value());
}

template <typename C>
void testConcurrentAccess() {
    C cache(64);
    constexpr int kThreads = 4, kIters = 4000;
    std::vector<std::thread> workers;
    workers.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t) {
        workers.emplace_back([&cache, t] {
            std::mt19937 rng(1234u + static_cast<unsigned>(t));
            for (int i = 0; i < kIters; ++i) {
                const int k = static_cast<int>(rng() % 512);
                switch (rng() % 3) {
                    case 0:  cache.put(k, k * 10);  break;
                    case 1:  (void)cache.get(k);    break;
                    default: (void)cache.erase(k);  break;
                }
            }
        });
    }
    for (auto& w : workers) w.join();

    assert(cache.size() <= cache.capacity());
    for (int k = 0; k < 512; ++k) {           // no corrupted values survived
        auto v = cache.get(k);
        if (v.has_value()) assert(*v == k * 10);
    }
    std::cout << "concurrent test done, size=" << cache.size() << '\n';
}

int main() {
    testEvictionOrderAndUpdates<LRUCache<std::string, int>>();
    testEraseAndCapacityEdge<LRUCache<std::string, int>>();
    testConcurrentAccess<LRUCache<int, int>>();
    std::cout << "all tests passed\n";
    return 0;
}
