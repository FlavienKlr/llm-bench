#include <algorithm>
#include <cassert>
#include <iostream>
#include <set>
#include <utility>
#include <vector>

class IntervalTree {
  using Interval = std::pair<int, int>;

  std::multiset<Interval> intervals_;

  struct Endpoint {
    int coord;
    bool isStart, isRightEndpoint;
    explicit Endpoint(int c, bool s, bool re)
        : coord(c), isStart(s), isRightEndpoint(re) {}
    bool operator<(const Endpoint& o) const {
      if (coord != o.coord) return coord < o.coord;
      if (isStart != o.isStart) return isStart < o.isStart;
      return isRightEndpoint < o.isRightEndpoint;
    }
  };

  std::multiset<Endpoint> events_;

  void insertEndpoints(const Interval& iv) {
    events_.emplace(iv.first, true, false);
    events_.emplace(iv.second, false, true);
  }

  void eraseEndpoints(const Interval& iv) {
    auto s = events_.find(Endpoint(iv.first, true, false));
    events_.erase(s);
    auto e = events_.find(Endpoint(iv.second, false, true));
    events_.erase(e);
  }

public:
  void insert(Interval iv) {
    if (iv.first > iv.second) std::swap(iv.first, iv.second);
    intervals_.insert(iv);
    insertEndpoints(iv);
  }

  bool erase(const Interval& iv) {
    auto it = intervals_.find(iv);
    if (it == intervals_.end()) return false;
    intervals_.erase(it);
    eraseEndpoints(iv);
    return true;
  }

  std::vector<Interval> query(int point) const {
    std::vector<Interval> result;
    auto range = events_.equal_range(Endpoint(point, false, false));
    for (auto ev = range.first; ev != range.second; ++ev) {
      if (ev->isStart) {
        auto iv = Interval(ev->coord, 0);
        auto r = intervals_.equal_range(iv);
        for (auto it = r.first; it != r.second; ++it) {
          if (it->second >= point) result.push_back(*it);
        }
      } else {
        result.push_back(Interval(point, ev->coord));
      }
    }
    return result;
  }

  bool empty() const { return intervals_.empty(); }
};

int main() {
  {
    IntervalTree t;
    assert(t.empty());
    assert(t.query(5).empty());
  }

  {
    IntervalTree t;
    t.insert({1, 10});
    t.insert({5, 15});
    t.insert({20, 30});

    {
      auto r = t.query(5);
      bool has1 = false, has2 = false;
      for (auto& iv : r) {
        if (iv == std::make_pair(1, 10)) has1 = true;
        if (iv == std::make_pair(5, 15)) has2 = true;
      }
      assert(has1 && has2);
    }

    {
      auto r = t.query(15);
      bool hasTouch = false;
      for (auto& iv : r) {
        if (iv == std::make_pair(5, 15)) hasTouch = true;
      }
      assert(hasTouch);
    }

    assert(t.erase({1, 10}));
    assert(!t.erase({1, 10}));
    assert(t.query(5).empty());
  }

  {
    IntervalTree t;
    t.insert({3, 7});
    t.insert({3, 7});
    auto r = t.query(5);
    assert(r.size() == 2);
    assert(t.erase({3, 7}));
    r = t.query(5);
    assert(r.size() == 1);
  }

  {
    IntervalTree t;
    t.insert({0, 5});
    assert(!t.query(-1).empty());
    assert(!t.query(6).empty());
  }

  std::cout << "All tests passed.\n";
}
