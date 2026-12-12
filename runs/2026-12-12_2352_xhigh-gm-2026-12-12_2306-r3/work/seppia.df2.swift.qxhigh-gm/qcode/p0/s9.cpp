#include <cassert>
#include <cstddef>
#include <cstdio>
#include <list>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Thread-safe LRU cache: front of list == most recently used, back == evicted first.
template <class Key, class Value>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : cap_(capacity) {}

    bool get(const Key& key, Value& out) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = idx_.find(key);
        if (it == idx_.end()) return false;
        seq_.splice(seq_.begin(), seq_, it->second.it);   // mark as MRU
        out = it->second.val;
        return true;
    }

    void put(const Key& key, const Value& val) {
        if (cap_ == 0) return;
        std::lock_guard<std::mutex> lk(mu_);
        if (auto it = idx_.find(key); it != idx_.end()) {  // update existing key
            it->second.val = val;
            seq_.splice(seq_.begin(), seq_, it->second.it);
            return;
        }
        if (idx_.size() >= cap_) {                         // capacity eviction
            idx_.erase(seq_.back().first);
            seq_.pop_back();
        }
        seq_.emplace_front(key, val);
        idx_.emplace(key, Entry{seq_.begin(), val});
    }

    bool erase(const Key& key) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = idx_.find(key);
        if (it == idx_.end()) return false;
        seq_.erase(it->second.it);
        idx_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lk(mu_);
        return idx_.size();
    }

    std::vector<Key> order() const {  // most-recently-used first (for tests)
        std::lock_guard<std::mutex> lk(mu_);
        std::vector<Key> out;
        out.reserve(seq_.size());
        for (const auto& kv : seq_) out.push_back(kv.first);
        return out;
    }

private:
    struct Entry {
        typename std::list<std::pair<Key, Value>>::iterator it;
        Value val;
    };
    std::size_t cap_;
    std::list<std::pair<Key, Value>> seq_;
    std::unordered_map<Key, Entry> idx_;
    mutable std::mutex mu_;
};

int main() {
    std::string s;
    int i;

    // eviction order, update of existing key, erase
    {
        LRUCache<int, std::string> c(3);
        c.put(1, "one"); c.put(2, "two"); c.put(3, "three");
        assert(c.get(1, s) && s == "one");                 // 1 becomes MRU
        const std::vector<int> want{1, 3, 2};
        assert(c.order() == want);
        c.put(2, "TWO");                                   // update, no growth
        assert(c.size() == 3 && c.get(2, s) && s == "TWO");
        const std::vector<int> want2{2, 1, 3};
        assert(c.order() == want2);
        c.put(4, "four");                                  // evicts LRU key 3
        assert(c.size() == 3 && !c.get(3, s));
        assert(c.get(1, s) && c.get(2, s) && c.get(4, s));
        assert(c.erase(1) && !c.erase(1));
        assert(c.size() == 2 && !c.get(1, s) && c.get(4, s));
        const std::vector<int> want3{4, 2};
        assert(c.order() == want3);
    }
    // capacity 1 keeps only the newest entry
    {
        LRUCache<int, int> c(1);
        c.put(7, 70); c.put(8, 80);
        assert(c.size() == 1 && !c.get(7, i) && c.get(8, i) && i == 80);
    }
    // zero capacity accepts nothing
    {
        LRUCache<int, int> c(0);
        c.put(1, 1);
        assert(c.size() == 0 && !c.get(1, i));
    }
    // concurrent access from 4 threads over overlapping key ranges
    {
        const std::size_t cap = 64;
        LRUCache<int, int> c(cap);
        std::vector<std::thread> ts;
        for (int t = 0; t < 4; ++t)
            ts.emplace_back([&c, t] {
                for (int n = 0; n < 20000; ++n) {
                    const int k = (t * 3 + n) % 80;
                    c.put(k, k * 100 + t);
                    int v;
                    c.get(k, v);
                    if (n % 5 == 0) c.erase(k);
                }
            });
        for (auto& th : ts) th.join();
        assert(c.size() <= cap);
    }
    std::puts("all tests passed");
    return 0;
}
