#include <algorithm>
#include <cassert>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

struct Interval {
  int lo, hi;
  Interval() : lo(0), hi(0) {}
  Interval(int l, int h) : lo(l), hi(h) {}
  friend bool operator<(const Interval& a, const Interval& b) { return a.lo < b.lo; }
  std::string str() const { return "[" + std::to_string(lo) + "," + std::to_string(hi) + "]"; }
};

struct Node {
  int maxHi;
  std::vector<Interval> ints;
  std::unique_ptr<Node> left, right;

  Node(const Interval& iv) : maxHi(iv.hi) { ints.push_back(iv); }

  void update() {
    maxHi = ints[0].hi;
    if (left) maxHi = std::max(maxHi, left->maxHi);
    if (right) maxHi = std::max(maxHi, right->maxHi);
  }

  void insert(const Interval& iv) {
    if (iv.lo <= ints[0].lo) {
      if (left) left->insert(iv); else ints.push_back(iv);
    } else if (iv.lo > ints.back().lo) {
      if (right) right->insert(iv); else ints.push_back(iv);
    } else {
      auto it = std::lower_bound(ints.begin(), ints.end(), iv);
      ints.insert(it, iv);
    }
    update();
  }

  bool erase(const Interval& iv) {
    if (iv.lo <= ints[0].lo) {
      if (left && left->erase(iv)) { update(); return true; }
      auto it = std::find(ints.begin(), ints.end(), iv);
      if (it != ints.end()) { ints.erase(it); update(); return true; }
      return false;
    }
    if (iv.lo > ints.back().lo) {
      if (right && right->erase(iv)) { update(); return true; }
      auto it = std::find(ints.begin(), ints.end(), iv);
      if (it != ints.end()) { ints.erase(it); update(); return true; }
      return false;
    }
    auto it = std::lower_bound(ints.begin(), ints.end(), iv);
    if (it != ints.end() && *it == iv) {
      ints.erase(it); update(); return true;
    }
    if (left && left->erase(iv)) { update(); return true; }
    if (right && right->erase(iv)) { update(); return true; }
    return false;
  }

  void query(int point, std::vector<Interval>& out) const {
    if (point < ints[0].lo) {
      if (left) left->query(point, out);
    } else if (point > ints.back().lo) {
      if (right) right->query(point, out);
      auto it = std::upper_bound(ints.begin(), ints.end(), Interval(point, INT32_MAX));
      for (auto jt = it; jt != ints.end(); ++jt)
        if (jt->hi >= point) out.push_back(*jt);
    } else {
      auto it = std::upper_bound(ints.begin(), ints.end(), Interval(point, INT32_MAX));
      for (auto jt = it; jt != ints.end(); ++jt) {
        if (jt->hi >= point) out.push_back(*jt);
      }
      if (left) left->query(point, out);
    }
  }
};

class IntervalTree {
  std::unique_ptr<Node> root;

  static void insertToRoot(std::unique_ptr<Node>& node, const Interval& iv) {
    if (!node) { node = std::make_unique<Node>(iv); return; }
    node->insert(iv);
  }

  static std::vector<Interval> collect(std::unique_ptr<Node>& node, int p) {
    std::vector<Interval> out;
    if (node) node->query(p, out);
    return out;
  }

 public:
  IntervalTree() = default;
  void insert(const Interval& iv) { insertToRoot(root, iv); }
  bool erase(const Interval& iv) { return root && root->erase(iv); }
  std::vector<Interval> query(int point) const {
    std::vector<Interval> out;
    if (root) root->query(point, out);
    std::sort(out.begin(), out.end());
    return out;
  }
  bool empty() const { return !root; }
};

int main() {
  // Empty tree
  IntervalTree t;
  assert(t.empty());
  assert(t.query(0).empty());

  // Insert some intervals
  Interval a(1, 5), b(3, 8), c(6, 10), d(12, 15), e(14, 20);
  t.insert(a); t.insert(b); t.insert(c); t.insert(d); t.insert(e);
  assert(!t.empty());

  // Query point 4: overlaps with a[1,5] and b[3,8]
  {
    auto res = t.query(4);
    assert(res.size() == 2);
    assert(res[0] == Interval(1, 5));
    assert(res[1] == Interval(3, 8));
  }

  // Query point 7: overlaps with b[3,8] and c[6,10]
  {
    auto res = t.query(7);
    assert(res.size() == 2);
    assert(res[0] == Interval(3, 8));
    assert(res[1] == Interval(6, 10));
  }

  // Query point 15: overlaps with d[12,15] and e[14,20]
  {
    auto res = t.query(15);
    assert(res.size() == 2);
    assert(res[0] == Interval(12, 15));
    assert(res[1] == Interval(14, 20));
  }

  // Touching endpoint: point 5 overlaps a[1,5] (inclusive)
  {
    auto res = t.query(5);
    assert(res.size() == 2); // a[1,5] and b[3,8]
  }

  // Touching endpoint: point 10 overlaps c[6,10] only
  {
    auto res = t.query(10);
    assert(res.size() == 1);
    assert(res[0] == Interval(6, 10));
  }

  // Point outside all intervals
  {
    auto res = t.query(25);
    assert(res.empty());
  }
  {
    auto res = t.query(0);
    assert(res.empty());
  }

  // Erase
  assert(t.erase(Interval(3, 8)));
  assert(!t.erase(Interval(3, 8))); // already erased
  {
    auto res = t.query(4);
    assert(res.size() == 1); // only a[1,5]
  }

  // Erase b, query 7: should be c[6,10]
  {
    auto res = t.query(7);
    assert(res.size() == 1);
    assert(res[0] == Interval(6, 10));
  }

  // Erase all
  t.erase(Interval(1, 5));
  t.erase(Interval(6, 10));
  t.erase(Interval(12, 15));
  t.erase(Interval(14, 20));
  assert(t.query(4).empty());
  assert(t.query(7).empty());
  assert(t.query(15).empty());

  std::cout << "All tests passed!\n";
  return 0;
}
