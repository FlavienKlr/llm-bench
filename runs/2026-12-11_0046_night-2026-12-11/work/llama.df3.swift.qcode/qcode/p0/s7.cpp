#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t cap) : capacity_(cap) {}

    std::optional<V> get(const K& key) {
        std::shared_lock<std::shared_mutex> lock{mtx_};
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        return it->second.value;
    }

    V get_or_throw(const K& key) const {
        std::shared_lock<std::shared_mutex> lock{mtx_};
        auto it = map_.find(key);
        return it->second.value;
    }

    void put(const K& key, const V& value) {
        std::unique_lock<std::shared_mutex> lock{mtx_};
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second.value = value;
            order_.splice(order_.begin(), order_, it->second.list_it);
            return;
        }
        if (map_.size() >= capacity_ && !order_.empty()) {
            auto last = std::prev(order_.end());
            map_.erase(last->first);
            order_.pop_back();
        }
        order_.push_front({key, value});
        map_[key] {key, order_.begin()};
    }

    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lock{mtx_};
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        order_.erase(it->second.list_it);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lock{mtx_};
        return map_.size();
    }

private:
    struct Entry { K first; V value; };
    std::size_t capacity_;
    mutable std::shared_mutex mtx_;
    std::list<Entry> order_;  // front = MRU
    std::unordered_map<K, Entry&> map_;
    // map_ values are list iterators stored as wrappers
    struct EntryWrap { K first; V value; std::list<Entry>::iterator list_it; };
    // Redesign: use simpler struct
    std::unordered_map<K, std::pair<V, std::list<Entry>::iterator>> map2_;
};

// Simplified correct version:
template <typename K, typename V>
class Cache {
public:
    explicit Cache(std::size_t cap) : cap_(cap) {}

    std::optional<V> get(const K& key) {
        std::shared_lock<std::shared_mutex> lk{mtx_};
        auto it = m_.find(key);
        if (it == m_.end()) return std::nullopt;
        return it->second.first;
    }

    void put(const K& key, const V& val) {
        std::unique_lock<std::shared_mutex> lk{mtx_};
        auto it = m_.find(key);
        if (it != m_.end()) {
            it->second.first = val;
            lst_.splice(lst_.begin(), lst_, it->second.second);
            return;
        }
        if (m_.size() >= cap_ && !lst_.empty()) {
            m_.erase(std::prev(lst_.end())->first);
            lst_.pop_back();
        }
        lst_.push_front({key, val});
        m_[key] = {val, lst_.begin()};
    }

    bool erase(const K& key) {
        std::unique_lock<std::shared_mutex> lk{mtx_};
        auto it = m_.find(key);
        if (it == m_.end()) return false;
        lst_.erase(it->second.second);
        m_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lk{mtx_};
        return m_.size();
    }

private:
    std::size_t cap_;
    mutable std::shared_mutex mtx_;
    std::list<std::pair<K, V>> lst_;  // front = MRU
    std::unordered_map<K, std::pair<V, std::list<std::pair<K,V>>::iterator>> m_;
};

int main() {
    // Eviction order test
    {
        Cache<int,int> c(3);
        c.put(1,10); c.put(2,20); c.put(3,30);
        c.get(1); // 1 becomes MRU → order: 1,3,2 → evict 2
        c.put(4,40);
        assert(c.get(2) == std::nullopt);
        assert(c.get(1).value() == 10);
        assert(c.get(3).value() == 30);
        assert(c.get(4).value() == 40);
    }
    // Update existing key
    {
        Cache<std::string,int> c(2);
        c.put("a",1); c.put("b",2);
        c.put("a",99);
        assert(c.get("a").value() == 99);
        c.put("c",3); // should evict "b"
        assert(c.get("b") == std::nullopt);
    }
    // Erase
    {
        Cache<int,int> c(2);
        c.put(1,1); c.put(2,2);
        assert(c.erase(1));
        assert(!c.erase(1));
        assert(c.get(1) == std::nullopt);
        assert(c.size() == 1);
    }
    // Concurrent access from 4 threads
    {
        Cache<int,int> c(50);
        std::vector<std::thread> threads;
        for (int t = 0; t < 4; ++t) {
            threads.emplace_back([&c, t]() {
                for (int i = 0; i < 200; ++i) {
                    int key = t * 1000 + i;
                    c.put(key, key);
                    c.get(key);
                    if (i % 3 == 0) c.erase(key);
                }
            });
        }
        for (auto& th : threads) th.join();
    }
    return 0;
}
