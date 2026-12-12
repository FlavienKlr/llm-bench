#include <cassert>
#include <list>
#include <mutex>
#include <optional>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>

template <typename K, typename V>
class LRUCache {
  std::size_t cap;
  std::list<K> order;
  std::unordered_map<K, std::pair<V, decltype(order)::iterator>> map;
  mutable std::mutex mtx;

 public:
  explicit LRUCache(std::size_t c) : cap{c} {
    if (cap == 0) throw std::invalid_argument("capacity");
  }

  void put(const K& k, const V& v) {
    std::scoped_lock lk{mtx};
    auto it = map.find(k);
    if (it != map.end()) {
      it->second.second = order.insert(order.begin(), k);
      order.erase(std::next(it->second.second));
      it->second.first = v;
      return;
    }
    if (map.size() == cap) {
      auto last = std::prev(order.end());
      map.erase(*last);
      order.pop_back();
    }
    map[k] = {v, order.insert(order.begin(), k)};
  }

  std::optional<V> get(const K& k) const {
    std::scoped_lock lk{mtx};
    auto it = map.find(k);
    if (it == map.end()) return std::nullopt;
    it->second.second = order.insert(order.begin(), k);
    order.erase(std::next(it->second.second));
    return it->second.first;
  }

  bool erase(const K& k) {
    std::scoped_lock lk{mtx};
    auto it = map.find(k);
    if (it == map.end()) return false;
    order.erase(it->second.second);
    map.erase(it);
    return true;
  }

  std::size_t size() const {
    std::scoped_lock lk{mtx};
    return map.size();
  }
};

int main() {
  {
    LRUCache<int, std::string> c{2};
    c.put(1, "one");
    c.put(2, "two");
    assert(c.get(1) == std::optional<std::string>{"one"});
    c.put(3, "three");  // evicts 2
    assert(!c.get(2).has_value());
    assert(c.get(3) == std::optional<std::string>{"three"});
    assert(c.size() == 2);
  }

  {
    LRUCache<int, int> c{2};
    c.put(1, 10);
    c.put(2, 20);
    c.put(1, 100);  // update existing
    assert(c.get(1) == std::optional<int>{100});
    c.put(3, 30);  // evicts 2 (oldest)
    assert(!c.get(2).has_value());
    assert(c.get(1) == std::optional<int>{100});
    assert(c.get(3) == std::optional<int>{30});
  }

  {
    LRUCache<int, int> c{2};
    c.put(1, 1);
    c.put(2, 2);
    assert(c.erase(1));
    assert(c.size() == 1);
    assert(!c.erase(1));
    assert(!c.get(1).has_value());
    c.put(3, 3);
    c.put(4, 4);
    assert(c.size() == 2);
    assert(!c.get(2).has_value());
  }

  {
    // capacity 1
    LRUCache<int, int> c{1};
    c.put(1, 1);
    c.put(2, 2);
    assert(!c.get(1).has_value());
    assert(c.get(2) == std::optional<int>{2});
  }

  {
    // concurrent access from 4 threads
    LRUCache<int, int> c{50};
    constexpr int N = 5000, T = 4;
    std::vector<std::thread> threads;
    for (int t = 0; t < T; ++t) {
      threads.emplace_back([&c, t]() {
        for (int i = 0; i < N; ++i) {
          int key = i * T + t;
          c.put(key, key);
          c.get(key);
          if (i % 5 == 0) c.erase(key + 1);
        }
      });
    }
    for (auto& th : threads) th.join();
    assert(c.size() <= 50);
  }

  std::puts("All tests passed.");
}
