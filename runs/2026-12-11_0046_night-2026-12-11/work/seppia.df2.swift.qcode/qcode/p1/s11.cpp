#include <algorithm>
#include <cassert>
#include <set>
#include <utility>
#include <vector>

class IntervalTree {
public:
  using Interval = std::pair<int,int>; // [lo, hi]

  void insert(Interval iv) {
    auto hint = tree.lower_bound(Interval{iv.first, iv.second});
    tree.insert(hint, iv);
  }

  bool erase(Interval iv) {
    auto it = tree.find(iv);
    if (it == tree.end()) return false;
    tree.erase(it);
    return true;
  }

  std::vector<Interval> query(int pt) const {
    std::vector<Interval> result;
    // All intervals with lo <= pt (prefix [begin, upper_bound({pt, INT_MAX})))
    auto hi_it = tree.upper_bound(Interval{pt, INT32_MAX});
    for (auto it = tree.begin(); it != hi_it; ++it)
      if (it->second >= pt)
        result.push_back(*it);
    return result;
  }

  bool empty() const { return tree.empty(); }
  std::size_t size() const { return tree.size(); }

private:
  std::set<Interval> tree; // ordered by lo, then hi
};

int main() {
  // --- empty tree ---
  {
    IntervalTree t;
    assert(t.empty());
    assert(t.query(0).empty());
    assert(!t.erase({0, 10}));
  }

  // --- single interval ---
  {
    IntervalTree t;
    t.insert({1, 5});
    assert(!t.empty());
    assert(t.query(1).size() == 1);   // left endpoint
    assert(t.query(5).size() == 1);   // right endpoint
    assert(t.query(3).size() == 1);   // inside
    assert(t.query(0).empty());       // before
    assert(t.query(6).empty());       // after
  }

  // --- multiple intervals, overlaps, touching endpoints ---
  {
    IntervalTree t;
    t.insert({1, 5});
    t.insert({5, 10});   // touches [1,5] at point 5
    t.insert({3, 7});
    t.insert({8, 12});
    t.insert({13, 15});  // non-touching gap

    // point 0: nothing
    assert(t.query(0).empty());

    // point 1: {1,5}
    auto r = t.query(1);
    assert(r.size() == 1 && r[0] == Interval{1, 5});

    // point 5: {1,5} and {5,10} both touch
    r = t.query(5);
    assert(r.size() == 2);

    // point 6: {5,10} and {3,7} overlap
    r = t.query(6);
    assert(r.size() == 2);

    // point 8: {5,10}, {8,12}
    r = t.query(8);
    assert(r.size() == 2);

    // point 12: {8,12}
    r = t.query(12);
    assert(r.size() == 1);

    // point 13: {13,15}
    r = t.query(13);
    assert(r.size() == 1);

    // point 16: nothing
    assert(t.query(16).empty());
  }

  // --- erase ---
  {
    IntervalTree t;
    t.insert({1, 5});
    t.insert({3, 7});
    t.insert({8, 12});

    assert(t.size() == 3);
    assert(t.erase({3, 7}));
    assert(t.size() == 2);
    assert(!t.erase({3, 7}));   // already removed

    // point 4: only {1,5} now
    auto r = t.query(4);
    assert(r.size() == 1 && r[0] == Interval{1, 5});

    // point 6: nothing (3,7 erased)
    assert(t.query(6).empty());

    // point 10: {8,12}
    r = t.query(10);
    assert(r.size() == 1);

    t.erase({1, 5});
    t.erase({8, 12});
    assert(t.empty());
    assert(t.query(0).empty());
  }

  // --- duplicate inserts ---
  {
    IntervalTree t;
    t.insert({2, 4});
    t.insert({2, 4});  // set deduplicates
    assert(t.size() == 1);
    assert(t.query(3).size() == 1);
  }

  // --- many intervals ---
  {
    IntervalTree t;
    for (int i = 0; i < 50; ++i)
      t.insert({i * 2, i * 2 + 5});
    // point 20: intervals with lo<=20 and hi>=20
    // i*2 <= 20 => i <= 10, i*2+5 >= 20 => i >= 7.5 => i >= 8 => i in {8,9,10}
    auto r = t.query(20);
    assert(r.size() == 3);
    // point 26: i*2<=26 => i<=13, i*2+5>=26 => i>=10.5 => i>=11 => i in {11,12,13}
    r = t.query(26);
    assert(r.size() == 3);
    // point 1: i*2<=1 => i=0, i*2+5>=1 => yes
    r = t.query(1);
    assert(r.size() == 1);
  }

  return 0;
}
