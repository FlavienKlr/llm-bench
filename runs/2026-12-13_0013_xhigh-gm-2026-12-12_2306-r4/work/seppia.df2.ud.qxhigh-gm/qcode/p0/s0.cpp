#include <cassert>
#include <cstddef>
#include <iostream>
#include <list>
#include <shared_mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : cap_(capacity) {}

    bool get(const K& key, V& out) {
        std::unique_lock<std::shared_mutex> lk(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.splice(order_.begin(), order_, it->second);  // mark as MRU
        out = it->second->second;
        return true;
    }

    void put(const K& key, const V& value) {
        if (cap_ == 0) return;
        std::unique_lock<std::shared_mutex> lk(mu_);
        if (auto it = map_.find(key); it != map_.end()) {   // update in place
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (order_.size() >= cap_) {                        // evict LRU (back)
            map_.erase(order_.back().first);
            order_.pop_back();
        }
        order_.push_front({key, value});
        map_.insert({key, order_.begin()});
    }

    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lk(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second);
        map_.erase(it);
        return true;
    }

    bool contains(const K& key) {
        std::shared_lock<std::shared_mutex> lk(mu_);
        return map_.find(key) != map_.end();
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lk(mu_);
        return map_.size();
    }

private:
    using List = std::list<std::pair<K, V>>;
    std::size_t cap_;
    mutable std::shared_mutex mu_;
    List order_;                                           // front = MRU, back = LRU
    std::unordered_map<K, typename List::iterator> map_;
};

int main() {
    std::string s;
    int n;

    // Test 1: eviction order (least-recently-used evicted first)
    {
        LRUCache<int, std::string> c(3);
        c.put(1, "one"); c.put(2, "two"); c.put(3, "three");
        assert(c.get(1, s) && s == "one");       // 1 becomes MRU, 2 becomes LRU
        c.put(4, "four");                        // evicts 2
        assert(!c.contains(2) && c.size() == 3);
        assert(c.contains(1) && c.contains(3) && c.contains(4));
        assert(c.get(3, s) && s == "three");     // 3 becomes MRU, 1 becomes LRU
        c.put(5, "five");                        // evicts 1
        assert(!c.contains(1) && !c.contains(2));
        assert(c.contains(3) && c.contains(4) && c.contains(5) && c.size() == 3);
    }

    // Test 2: put on existing key updates value and refreshes recency
    {
        LRUCache<int, int> c(2);
        c.put(1, 10); c.put(2, 20);
        c.put(1, 11);                            // update; 1 becomes MRU, 2 is LRU
        assert(c.size() == 2);
        c.put(3, 30);                            // evicts 2, not 1
        assert(!c.contains(2));
        assert(c.get(1, n) && n == 11);
        assert(c.get(3, n) && n == 30);
    }

    // Test 3: erase
    {
        LRUCache<int, int> c(3);
        c.put(1, 1); c.put(2, 2);
        assert(c.erase(1));                      // existing key removed
        assert(!c.erase(1));                     // missing key reports false
        assert(c.size() == 1 && !c.contains(1));
        assert(!c.get(1, n));
        c.put(1, 5);                             // re-insertion works
        assert(c.get(1, n) && n == 5 && c.size() == 2);
    }

    // Test 4: concurrent access from 4 threads (mixed put/get/erase)
    {
        constexpr int kIters = 20000, kCap = 64;
        LRUCache<int, int> c(kCap);
        std::thread workers[4];
        for (int t = 0; t < 4; ++t) {
            workers[t] = std::thread([&c, t] {
                int v = 0;
                for (int i = 0; i < kIters; ++i) {
                    int key = t * 100000 + i;    // disjoint per-thread key space
                    c.put(key, i);
                    (void)c.get(key - 1, v);
                    if (i % 3 == 0) c.erase(key - 2);
                }
            });
        }
        for (auto& w : workers) w.join();
        assert(c.size() <= kCap);
        c.put(424242, 7);                        // cache still fully functional
        assert(c.get(424242, n) && n == 7);
        assert(c.size() <= kCap);
    }

    std::cout << "All tests passed.\n";
    return 0;
}
