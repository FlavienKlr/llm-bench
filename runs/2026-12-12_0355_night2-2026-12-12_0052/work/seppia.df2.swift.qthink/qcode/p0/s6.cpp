// Thread-safe LRU cache (C++17) with unit tests. g++ -std=c++17 -pthread
#include <atomic>
#include <cassert>
#include <cstddef>
#include <iostream>
#include <list>
#include <mutex>
#include <random>
#include <shared_mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename K, typename V>
class LRUCache {
public:
    using Map = std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator>;

    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}
    LRUCache(const LRUCache&) = delete;
    LRUCache& operator=(const LRUCache&) = delete;

    // Returns false on miss; on hit refreshes recency.
    bool get(const K& key, V& out) {
        std::unique_lock<std::shared_mutex> lk(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        out = it->second->second;
        order_.splice(order_.begin(), order_, it->second);  // node identity kept
        return true;
    }

    void put(const K& key, const V& value) {
        if (capacity_ == 0) return;
        std::unique_lock<std::shared_mutex> lk(mu_);
        if (auto it = index_.find(key); it != index_.end()) {
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }
        if (index_.size() >= capacity_) {  // evict least recently used
            index_.erase(order_.back().first);
            order_.pop_back();
        }
        order_.push_front({key, value});
        index_[key] = order_.begin();
    }

    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lk(mu_);
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        order_.erase(it->second);
        index_.erase(it);
        return true;
    }

    void clear() {
        std::unique_lock<std::shared_mutex> lk(mu_);
        order_.clear();
        index_.clear();
    }

    bool contains(const K& key) const {
        std::shared_lock<std::shared_mutex> lk(mu_);
        return index_.find(key) != index_.end();
    }
    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lk(mu_);
        return index_.size();
    }
    std::size_t capacity() const noexcept { return capacity_; }

    std::vector<K> lruToMru() const {  // test helper
        std::shared_lock<std::shared_mutex> lk(mu_);
        std::vector<K> out;
        out.reserve(order_.size());
        for (auto it = order_.rbegin(); it != order_.rend(); ++it) out.push_back(it->first);
        return out;
    }

    bool consistent() const {  // index <-> list invariant
        std::shared_lock<std::shared_mutex> lk(mu_);
        if (index_.size() != order_.size()) return false;
        std::size_t n = 0;
        for (auto it = order_.begin(); it != order_.end(); ++it, ++n) {
            auto f = index_.find(it->first);
            if (f == index_.end() || f->second != it) return false;
        }
        return n == order_.size();
    }

private:
    std::size_t capacity_;
    mutable std::shared_mutex mu_;
    std::list<std::pair<K, V>> order_;  // front = MRU, back = LRU
    Map index_;
};

int main() {
    {  // eviction order
        LRUCache<int, std::string> c(2);
        c.put(1, "a"); c.put(2, "b");
        std::string v;
        assert(c.get(1, v) && v == "a");                 // 1 -> MRU
        c.put(3, "c");                                    // evicts 2
        assert(!c.contains(2) && c.contains(1) && c.contains(3));
        assert((c.lruToMru() == std::vector<int>{1, 3}));
        c.put(4, "d");                                    // evicts 1
        assert(!c.contains(1) && c.contains(3) && c.contains(4));
        assert(c.size() == 2 && c.capacity() == 2);
        assert(c.consistent());
    }
    {  // update of existing key refreshes recency, keeps size
        LRUCache<int, int> u(2);
        u.put(1, 10); u.put(2, 20);
        u.put(1, 11);
        int v = 0;
        assert(u.get(1, v) && v == 11);
        assert(u.size() == 2);
        u.put(3, 30);
        assert(!u.contains(2) && u.contains(1) && u.contains(3));
    }
    {  // erase + zero-capacity edge case
        LRUCache<std::string, int> e(3);
        e.put("x", 1); e.put("y", 2); e.put("z", 3);
        assert(e.erase("y") && !e.erase("y"));
        assert(e.size() == 2 && !e.contains("y"));
        e.put("w", 4);                                    // evicts LRU "x"
        assert(!e.contains("x") && e.contains("z") && e.contains("w"));
        e.clear();
        assert(e.size() == 0);
        LRUCache<int, int> zero(0);
        zero.put(1, 1);
        int v = 0;
        assert(zero.size() == 0 && !zero.get(1, v) && !zero.erase(1));
    }
    {  // 4 concurrent threads
        LRUCache<int, int> cc(64);
        std::atomic<long long> hits{0}, misses{0};
        std::vector<std::thread> ts;
        for (int t = 0; t < 4; ++t)
            ts.emplace_back([&, t] {
                std::mt19937 rng(1234u + t);
                for (int i = 0; i < 20000; ++i) {
                    int k = static_cast<int>(rng() % 100);
                    int mode = static_cast<int>(rng() % 10);
                    if (mode < 2) {
                        cc.erase(k);
                    } else if (mode % 2 == 0) {
                        int out = 0;
                        if (cc.get(k, out)) {
                            assert(out == k * 3);
                            ++hits;
                        } else ++misses;
                    } else cc.put(k, k * 3);
                }
            });
        for (auto& th : ts) th.join();
        assert(cc.size() <= cc.capacity());
        assert(hits + misses > 0 && cc.consistent());
        std::lock_guard<std::mutex> unused;  // (unused guard, keeps header used)
    }
    std::cout << "all tests passed\n";
    return 0;
}
