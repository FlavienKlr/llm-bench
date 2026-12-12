#include <algorithm>
#include <cassert>
#include <iostream>
#include <set>
#include <utility>
#include <vector>

class IntervalTree {
public:
  // Intervals are half-open [lo, hi). Empty intervals (lo == hi) are ignored.
  // Overlap with a point p means lo <= p < hi.
  void insert(int lo, int hi) {
    if (lo >= hi) return;
    // Store keyed by lo; ties broken by hi (larger hi after smaller hi for same lo).
    starts_.insert({lo, hi});
    // Track max hi seen in the subtree at each starting lo bucket.
    if (hi > maxHi_) maxHi_ = hi;
  }

  void erase(int lo, int hi) {
    auto it = starts_.find({lo, hi});
    if (it != starts_.end()) {
      starts_.erase(it);
      // Recompute maxHi_ — acceptable for modest tree sizes.
      recomputeMax();
    }
  }

  // Returns all intervals [lo, hi) that overlap the point p (lo <= p < hi).
  std::vector<std::pair<int, int>> queryPoint(int p) const {
    std::vector<std::pair<int, int>> result;
    if (starts_.empty() || p >= maxHi_) return result;

    // All intervals with lo <= p: advance to the first element with key > p, then go back.
    auto it = starts_.upper_bound({p, INT32_MAX});
    // it points past all intervals whose lo <= p. We need to check all of those.
    // Also check if there's an interval with lo == p that upper_bound skipped? No, upper_bound gives first > {p, INT32_MAX}, so all with first <= p are before it.
    // Iterate from begin up to (but not including) it, collecting those where hi > p.
    for (auto jt = starts_.begin(); jt != it; ++jt) {
      if (jt->second > p) {
        result.push_back(*jt);
      }
    }
    return result;
  }

  bool empty() const { return starts_.empty(); }

private:
  std::set<std::pair<int, int>> starts_; // (lo, hi)
  int maxHi_ = INT32_MIN;

  void recomputeMax() {
    maxHi_ = INT32_MIN;
    for (auto& [lo, hi] : starts_) {
      if (hi > maxHi_) maxHi_ = hi;
    }
  }
};

// ---------- Tests ----------
int main() {
  // --- Empty tree ---
  {
    IntervalTree t;
    assert(t.empty());
    assert(t.queryPoint(0).empty());
    assert(t.queryPoint(5).empty());
    // Erase on empty tree should not crash.
    t.erase(1, 2);
  }

  // --- Single interval overlapping / not overlapping ---
  {
    IntervalTree t;
    t.insert(3, 7); // [3, 7)
    assert(!t.empty());

    // Point 3 should overlap: 3 >= 3 && 3 < 7
    {
      auto r = t.queryPoint(3);
      assert(r.size() == 1);
      assert(r[0] == std::make_pair(3, 7));
    }
    // Point 6 overlaps
    {
      auto r = t.queryPoint(6);
      assert(r.size() == 1);
    }
    // Point 7 does NOT overlap (half-open)
    {
      auto r = t.queryPoint(7);
      assert(r.empty());
    }
    // Point 2 does not overlap
    {
      auto r = t.queryPoint(2);
      assert(r.empty());
    }
  }

  // --- Touching endpoints (half-open semantics) ---
  {
    IntervalTree t;
    t.insert(1, 4);
    t.insert(4, 8);
    // Point 4: should match [4,8) but not [1,4)
    {
      auto r = t.queryPoint(4);
      assert(r.size() == 1);
      assert(r[0] == std::make_pair(4, 8));
    }
  }

  // --- Multiple overlapping intervals ---
  {
    IntervalTree t;
    t.insert(0, 10);
    t.insert(5, 15);
    t.insert(3, 7);
    // Point 6: all three overlap
    {
      auto r = t.queryPoint(6);
      assert(r.size() == 3);
    }
    // Point 0: only [0,10)
    {
      auto r = t.queryPoint(0);
      assert(r.size() == 1);
      assert(r[0] == std::make_pair(0, 10));
    }
    // Point 10: [5,15) overlaps, [0,10) and [3,7) don't
    {
      auto r = t.queryPoint(10);
      assert(r.size() == 1);
      assert(r[0] == std::make_pair(5, 15));
    }
  }

  // --- Erase ---
  {
    IntervalTree t;
    t.insert(1, 5);
    t.insert(3, 8);
    t.insert(6, 10);

    // Before erase, point 4 should match [1,5) and [3,8)
    {
      auto r = t.queryPoint(4);
      assert(r.size() == 2);
    }

    // Erase [1,5)
    t.erase(1, 5);
    {
      auto r = t.queryPoint(4);
      assert(r.size() == 1);
      assert(r[0] == std::make_pair(3, 8));
    }

    // Erase non-existent interval should be safe.
    t.erase(100, 200);

    // Erase remaining
    t.erase(3, 8);
    t.erase(6, 10);
    assert(t.empty());
    assert(t.queryPoint(7).empty());
  }

  // --- Empty intervals ignored ---
  {
    IntervalTree t;
    t.insert(5, 5); // empty interval, should be ignored
    assert(t.empty());
    assert(t.queryPoint(5).empty());
  }

  std::cout << "All tests passed.\n";
  return 0;
}
