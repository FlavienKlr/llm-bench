#include <cassert>
#include <cstddef>
#include <iostream>
#include <list>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <utility>

template <typename K, typename V>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : _capacity(capacity) {
        assert(capacity > 0);
    }

    // Inserts or updates a key; moves it to most-recently-used position.
    void put(const K& key, const V& value) {
        std::lock_guard<std::mutex> lock(_mutex);
        auto it = _map.find(key);
        if (it != _map.end()) {
            it->second.value = value;
            _list.splice(_list.begin(), _list, it->second.it);
            return;
        }
        if (_list.size() >= _capacity) { // evict least-recently-used (tail)
            _map.erase(_list.back().first);
            _list.pop_back();
        }
        _list.emplace_front(key, value);
        _map.emplace(key, Entry{_list.begin(), value});
    }

    // Returns true and sets out if found; refreshes recency.
    bool get(const K& key, V& out) {
        std::lock_guard<std::mutex> lock(_mutex);
        auto it = _map.find(key);
        if (it == _map.end()) return false;
        _list.splice(_list.begin(), _list, it->second.it);
        out = it->second.value;
        return true;
    }

    // Returns true if the key existed and was removed.
    bool erase(const K& key) {
        std::lock_guard<std::mutex> lock(_mutex);
        auto it = _map.find(key);
        if (it == _map.end()) return false;
        _list.erase(it->second.it);
        _map.erase(it);
        return true;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _map.size();
    }

private:
    using List = std::list<std::pair<K, V>>;
    struct Entry { typename List::iterator it; V value; };

    std::size_t _capacity;
    mutable std::mutex _mutex;
    List _list;                            // front = most recently used
    std::unordered_map<K, Entry> _map;
};

int main() {
    int v = 0;

    // --- eviction order ---
    LRUCache<int, int> cache(2);
    cache.put(1, 10);
    cache.put(2, 20);
    assert(cache.get(1, v) && v == 10);    // 1 becomes MRU; 2 is LRU
    cache.put(3, 30);                      // must evict key 2
    assert(!cache.get(2, v));
    assert(cache.get(1, v) && v == 10);
    assert(cache.get(3, v) && v == 30);
    assert(cache.size() == 2);

    // --- update of existing key ---
    cache.put(1, 111);
    cache.put(3, 333);
    assert(cache.size() == 2);
    assert(cache.get(1, v) && v == 111);
    assert(cache.get(3, v) && v == 333);
    cache.put(1, 222);                     // update again, recency refreshed
    assert(cache.get(1, v) && v == 222);
    assert(cache.get(3, v) && v == 333);

    // --- erase ---
    assert(cache.erase(1));
    assert(!cache.get(1, v));
    assert(!cache.erase(1));               // erasing twice returns false
    assert(cache.size() == 1);

    // --- capacity 1 edge case ---
    LRUCache<int, int> single(1);
    single.put(7, 70);
    single.put(8, 80);                     // evicts key 7
    assert(!single.get(7, v) && single.get(8, v) && v == 80);

    // --- concurrent access from 4 threads ---
    constexpr std::size_t kCap = 100;
    LRUCache<int, int> cc(kCap);
    std::thread workers[4];
    for (int t = 0; t < 4; ++t) {
        workers[t] = std::thread([&cc, t] {
            int val = 0;
            for (int i = 0; i < 2000; ++i) {
                const int key = (t * 7 + i) % 150;
                switch (i % 4) {
                    case 0: cc.put(key, key * 10 + t); break;
                    case 1: cc.get(key, val); break;
                    case 2: cc.erase(key); break;
                    default: assert(cc.size() <= kCap); break;
                }
            }
        });
    }
    for (auto& th : workers) th.join();
    assert(cc.size() <= kCap);             // no crash, deadlock, or over-capacity

    std::cout << "All tests passed.\n";
    return 0;
}
