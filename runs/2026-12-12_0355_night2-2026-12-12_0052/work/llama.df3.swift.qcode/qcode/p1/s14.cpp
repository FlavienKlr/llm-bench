#include <algorithm>
#include <cassert>
#include <iostream>
#include <set>
#include <vector>

struct Interval {
  int lo, hi;
  bool operator<(const Interval& o) const {
    return lo != o.lo ? lo < o.lo : hi < o.hi;
  }
};

class IntervalTree {
  std::set<Interval> m_startSorted;  // ordered by lo
  std::set<std::pair<int, Interval>> m_endSorted;  // ordered by hi

 public:
  bool insert(int lo, int hi) {
    assert(lo <= hi);
    if (m_startSorted.count({lo, hi})) return false;
    m_startSorted.insert({lo, hi});
    m_endSorted.insert({hi, {lo, hi}});
    return true;
  }

  bool erase(int lo, int hi) {
    if (!m_startSorted.erase({lo, hi})) return false;
    m_endSorted.erase({hi, {lo, hi}});
    return true;
  }

  std::vector<Interval> query(int point) const {
    std::vector<Interval> res;
    auto it = m_endSorted.lower_bound({point, {}});
    while (it != m_endSorted.end()) {
      if (it->first < point) break;
      res.push_back(it->second);
      ++it;
    }
    return res;
  }

  bool empty() const { return m_startSorted.empty(); }
  size_t size() const { return m_startSorted.size(); }
};

int main() {
  // --- empty tree ---
  IntervalTree t;
  assert(t.empty());
  assert(t.query(0).empty());
  assert(!t.erase(1, 5));
  assert(t.size() == 0);

  // --- basic inserts & overlaps ---
  assert(t.insert(1, 5));
  assert(t.insert(3, 7));
  assert(t.insert(8, 10));
  assert(t.insert(12, 15));
  assert(!t.empty());
  assert(t.size() == 4);

  // no duplicate insert
  assert(!t.insert(1, 5));

  // query point 0: no overlap
  assert(t.query(0).empty());

  // query point 4: overlaps [1,5] and [3,7]
  {
    auto r = t.query(4);
    assert(r.size() == 2);
  }

  // query point 1: overlaps [1,5]
  {
    auto r = t.query(1);
    assert(r.size() == 1);
    assert(r[0].lo == 1 && r[0].hi == 5);
  }

  // query point 10: overlaps [8,10] (touching endpoint)
  {
    auto r = t.query(10);
    assert(r.size() == 1);
    assert(r[0].lo == 8 && r[0].hi == 10);
  }

  // query point 12: overlaps [12,15] (start endpoint)
  {
    auto r = t.query(12);
    assert(r.size() == 1);
    assert(r[0].lo == 12 && r[0].hi == 15);
  }

  // query point 3: overlaps [1,5] and [3,7] (start endpoint of [3,7])
  {
    auto r = t.query(3);
    assert(r.size() == 2);
  }

  // query point 6: overlaps [3,7] only
  {
    auto r = t.query(6);
    assert(r.size() == 1);
    assert(r[0].lo == 3 && r[0].hi == 7);
  }

  // query point 20: no overlap
  assert(t.query(20).empty());

  // --- erase ---
  assert(t.erase(3, 7));
  assert(t.size() == 3);
  assert(!t.erase(3, 7));  // already erased

  // after erasing [3,7], query 4 only hits [1,5]
  {
    auto r = t.query(4);
    assert(r.size() == 1);
    assert(r[0].lo == 1 && r[0].hi == 5);
  }

  // query 6 no longer matches anything
  assert(t.query(6).empty());

  // --- erase all, tree becomes empty ---
  assert(t.erase(1, 5));
  assert(t.erase(8, 10));
  assert(t.erase(12, 15));
  assert(t.empty());
  assert(t.query(5).empty());

  // --- touching endpoints at both sides ---
  {
    IntervalTree t2;
    t2.insert(2, 4);
    t2.insert(4, 6);
    // point 4 overlaps both (right endpoint of first, left of second)
    auto r = t2.query(4);
    assert(r.size() == 2);
  }

  // --- single-point interval ---
  {
    IntervalTree t3;
    t3.insert(5, 5);
    auto r = t3.query(5);
    assert(r.size() == 1);
    assert(t3.query(4).empty());
    assert(t3.query(6).empty());
  }

  std::cout << "All tests passed.\n";
  return 0;
}
