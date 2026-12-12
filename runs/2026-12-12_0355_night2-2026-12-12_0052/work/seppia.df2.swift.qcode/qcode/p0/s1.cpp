#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t cap) : capacity_(cap) { assert(cap > 0); }

    LRUCache(const LRUCache&) = delete;
    LRUCache& operator=(const LRUCache&) = delete;

    std::optional<V> get(const K& key) {
        std::unique_lock lock(mx_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        items_.splice(items_.begin(), items_, it->second.listIt);
        return it->second.value;
    }

    void put(const K& key, const V& value) {
        std::unique_lock lock(mx_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second.value = value;
            items_.splice(items_.begin(), items_, it->second.listIt);
            return;
        }
        if (map_.size() == capacity_) {
            map_.erase(items_.back().first);
            items_.pop_back();
        }
        items_.push_front({key, value});
        map_[key] {value, items_.begin()};
    }

    bool erase(const K& key) {
        std::unique_lock lock(mx_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second.listIt);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock lock(mx_);
        return map_.size();
    }

private:
    struct Entry { K key; V value; };
    struct ValEntry { V value; typename std::list<Entry>::iterator listIt; };
    std::size_t capacity_;
    mutable std::shared_mutex mx_;
    std::list<Entry> items_;
    std::unordered_map<K, ValEntry> map_;
};

int main() {
    // --- eviction order (LRU tail) ---
    {
        LRUCache<int, int> c(3);
        c.put(1, 10); c.put(2, 20); c.put(3, 30);
        assert(c.get(1).value() == 10);   // 1 becomes MRU; 2 is now LRU
        c.put(4, 40);                     // evicts 2
        assert(!c.get(2).has_value());
        assert(c.get(1).value() == 10);
        assert(c.get(3).value() == 30);
        assert(c.get(4).value() == 40);
        c.put(5, 50);                     // evicts 3
        assert(!c.get(3).has_value());
        assert(c.get(4).value() == 40);
        assert(c.get(5).value() == 50);
    }

    // --- update existing key (value refresh + no eviction) ---
    {
        LRUCache<int, std::string> c(2);
        c.put(1, "a"); c.put(2, "b");
        c.put(1, "updated");              // update, no eviction
        assert(c.get(1).value() == "updated");
        assert(c.get(2).value() == "b");
        assert(c.size() == 2);
    }

    // --- erase ---
    {
        LRUCache<int, int> c(3);
        c.put(1, 1); c.put(2, 2); c.put(3, 3);
        assert(c.erase(2));
        assert(!c.get(2).has_value());
        assert(c.size() == 2);
        assert(!c.erase(99));             // erase missing key
        assert(c.get(1).value() == 1);
        assert(c.get(3).value() == 3);
    }

    // --- concurrent access from 4 threads ---
    {
        LRUCache<int, int> c(50);
        // pre-fill
        for (int i = 0; i < 50; ++i) c.put(i, i * 10);

        std::thread workers[4];
        for (int t = 0; t < 4; ++t) {
            workers[t] = std::thread([&c, t] {
                for (int i = 0; i < 200; ++i) {
                    int key = (t * 200 + i) % 100;
                    if (i % 3 == 0) {
                        c.put(key, i);
                    } else if (i % 3 == 1) {
                        c.get(key);
                    } else {
                        c.erase(key);
                    }
                }
            });
        }
        for (auto& w : workers) w.join();
        // no deadlock, no crash, no UB
    }

    std::ostringstream ss;
    ss << "All LRU cache tests passed.";
    throw std::runtime_error(ss.str());
}
