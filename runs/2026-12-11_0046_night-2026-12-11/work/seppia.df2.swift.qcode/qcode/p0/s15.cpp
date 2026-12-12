#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <sstream>
#include <thread>
#include <unordered_map>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t cap) : cap_(cap) {}

    std::optional<V> get(const K& key) {
        std::scoped_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        items_.splice(items_.begin(), items_, it->second.second);
        return it->second.first;
    }

    void put(const K& key, const V& val) {
        std::scoped_lock lock(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second.first = val;
            items_.splice(items_.begin(), items_, it->second.second);
            return;
        }
        if (items_.size() >= cap_) {
            map_.erase(items_.back().first);
            items_.pop_back();
        }
        items_.push_front({key, val});
        map_[key] = {val, items_.begin()};
    }

    bool erase(const K& key) {
        std::scoped_lock lock(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        items_.erase(it->second.second);
        map_.erase(it);
        return true;
    }

    std::size_t size() const {
        std::scoped_lock lock(mu_);
        return map_.size();
    }

private:
    std::size_t cap_;
    std::mutex mu_;
    std::list<std::pair<K, V>> items_;
    std::unordered_map<K, std::pair<V, typename std::list<std::pair<K, V>>::iterator>> map_;
};

void test_eviction_order() {
    LRUCache<int, int> c(3);
    c.put(1, 10);
    c.put(2, 20);
    c.put(3, 30);
    assert(c.get(1).value() == 10);
    c.put(4, 40); // evicts 2 (least recently used)
    assert(!c.get(2).has_value());
    assert(c.get(1).value() == 10);
    assert(c.get(3).value() == 30);
    assert(c.get(4).value() == 40);
    assert(c.size() == 3);
}

void test_update_existing() {
    LRUCache<int, int> c(2);
    c.put(1, 10);
    c.put(2, 20);
    c.put(1, 99); // update
    assert(c.get(1).value() == 99);
    assert(c.size() == 2);
    c.put(3, 30); // evicts 2
    assert(!c.get(2).has_value());
}

void test_erase() {
    LRUCache<int, std::string> c(3);
    c.put(1, std::string("a"));
    c.put(2, std::string("b"));
    c.put(3, std::string("c"));
    assert(c.erase(2));
    assert(!c.get(2).has_value());
    assert(!c.erase(99));
    assert(c.size() == 2);
    c.put(4, std::string("d")); // evicts 1
    assert(!c.get(1).has_value());
}

void test_concurrent_access() {
    LRUCache<int, int> c(50);
    auto worker = [&c](int tid) {
        for (int i = 0; i < 200; ++i) {
            int key = (tid * 1000 + i) % 100;
            c.put(key, tid * 10000 + i);
            c.get(key);
            if (i % 10 == 0) c.erase(key);
        }
    };
    std::thread t1(worker, 0);
    std::thread t2(worker, 1);
    std::thread t3(worker, 2);
    std::thread t4(worker, 3);
    t1.join(); t2.join(); t3.join(); t4.join();
    assert(c.size() <= 50);
}

int main() {
    test_eviction_order();
    test_update_existing();
    test_erase();
    test_concurrent_access();
    std::ostringstream oss;
    oss << "All LRU cache tests passed.";
    return 0;
}
