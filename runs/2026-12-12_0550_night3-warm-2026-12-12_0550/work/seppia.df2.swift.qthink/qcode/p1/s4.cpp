// Centered interval tree: insert, erase and stabbing queries.
// query(p) returns every stored interval that contains p, sorted by (lo, hi).
// Intervals are closed [lo, hi], so touching endpoints match: query(b) on
// [a,b] and [b,c] reports both.
#include <algorithm>
#include <cassert>
#include <climits>
#include <cstddef>
#include <iostream>
#include <memory>
#include <vector>

struct Interval {
  int lo = 0;
  int hi = 0;
};

inline bool operator==(const Interval& a, const Interval& b) {
  return a.lo == b.lo && a.hi == b.hi;
}
inline bool operator<(const Interval& a, const Interval& b) {
  return a.lo != b.lo ? a.lo < b.lo : a.hi < b.hi;
}
inline Interval I(int lo, int hi) { return Interval{lo, hi}; }

class IntervalTree {
 public:
  void insert(Interval iv) {
    if (iv.hi < iv.lo) std::swap(iv.lo, iv.hi);   // tolerate inverted input
    insertRec(root_, iv);
    ++size_;
  }

  bool erase(Interval iv) {                        // removes exactly one copy
    if (iv.hi < iv.lo) std::swap(iv.lo, iv.hi);
    if (!eraseRec(root_, iv)) return false;
    --size_;
    return true;
  }

  std::vector<Interval> query(int p) const {
    std::vector<Interval> out;
    queryRec(root_.get(), p, out);
    std::sort(out.begin(), out.end());
    return out;
  }

  bool empty() const { return size_ == 0; }
  std::size_t size() const { return size_; }

 private:
  struct Node {
    int center = 0;               // every item stored at this node spans center
    std::vector<Interval> items;  // items with lo <= center <= hi
    std::unique_ptr<Node> left;   // holds items with hi <  center
    std::unique_ptr<Node> right;  // holds items with lo >  center
    int maxHi = INT_MIN;          // largest hi in this subtree, items included
  };

  std::unique_ptr<Node> root_;
  std::size_t size_ = 0;

  static int centerOf(const Interval& iv) { return iv.lo + (iv.hi - iv.lo) / 2; }

  static void pull(Node* n) {
    int m = INT_MIN;
    for (const Interval& iv : n->items) m = std::max(m, iv.hi);
    if (n->left) m = std::max(m, n->left->maxHi);
    if (n->right) m = std::max(m, n->right->maxHi);
    n->maxHi = m;
  }

  static void insertRec(std::unique_ptr<Node>& up, const Interval& iv) {
    if (!up) {
      auto n = std::make_unique<Node>();
      n->center = centerOf(iv);
      n->items.push_back(iv);
      n->maxHi = iv.hi;
      up = std::move(n);
      return;
    }
    Node* n = up.get();
    if (iv.hi < n->center) insertRec(n->left, iv);
    else if (iv.lo > n->center) insertRec(n->right, iv);
    else n->items.push_back(iv);      // straddles the center: keep it here
    pull(n);
  }

  static bool eraseRec(std::unique_ptr<Node>& up, const Interval& iv) {
    if (!up) return false;
    Node* n = up.get();
    if (iv.hi < n->center) { if (!eraseRec(n->left, iv)) return false; pull(n); return true; }
    if (iv.lo > n->center) { if (!eraseRec(n->right, iv)) return false; pull(n); return true; }
    auto pos = std::find(n->items.begin(), n->items.end(), iv);
    if (pos == n->items.end()) return false;
    n->items.erase(pos);
    pull(n);
    return true;
  }

  static void queryRec(const Node* n, int p, std::vector<Interval>& out) {
    if (n == nullptr || p > n->maxHi) return;
    for (const Interval& iv : n->items)
      if (iv.lo <= p && p <= iv.hi) out.push_back(iv);
    // Items in the other child lie strictly on one side of the center, so only
    // this branch can hold intervals containing p.
    if (p < n->center) queryRec(n->left.get(), p, out);
    else queryRec(n->right.get(), p, out);
  }
};

static void check(const IntervalTree& t, int p, std::vector<Interval> want) {
  std::vector<Interval> got = t.query(p);
  if (got != want) {
    std::cerr << "query(" << p << ") mismatch\n";
    assert(false);
  }
}

int main() {
  IntervalTree t;

  // Empty tree.
  assert(t.empty() && t.size() == 0);
  check(t, -7, {});
  check(t, 0, {});
  check(t, 42, {});
  assert(!t.erase(I(1, 5)));
  assert(t.empty());

  // Overlaps and touching endpoints; gap between 6 and 8.
  t.insert(I(1, 5)); t.insert(I(2, 3)); t.insert(I(4, 6));
  t.insert(I(8, 9)); t.insert(I(9, 9)); t.insert(I(10, 12));
  assert(!t.empty() && t.size() == 6);
  check(t, -7, {});
  check(t, 0, {});
  check(t, 1, {I(1, 5)});
  check(t, 2, {I(1, 5), I(2, 3)});
  check(t, 3, {I(1, 5), I(2, 3), I(4, 6)});
  check(t, 5, {I(1, 5), I(4, 6)});    // upper endpoint of [1,5], inside [4,6]
  check(t, 6, {I(4, 6)});
  check(t, 7, {});
  check(t, 8, {I(8, 9)});
  check(t, 9, {I(8, 9), I(9, 9)});    // touching endpoints at 9
  check(t, 10, {I(10, 12)});
  check(t, 12, {I(10, 12)});
  check(t, 13, {});

  // Duplicate intervals are separate entries.
  t.insert(I(1, 5));
  assert(t.size() == 7);
  check(t, 3, {I(1, 5), I(1, 5), I(2, 3), I(4, 6)});
  assert(t.erase(I(1, 5)) && t.size() == 6);
  check(t, 3, {I(1, 5), I(2, 3), I(4, 6)});

  // Erase: absent values rejected, present values removed once.
  assert(!t.erase(I(100, 200)));
  assert(!t.erase(I(3, 3)));
  assert(t.erase(I(2, 3)));
  check(t, 3, {I(1, 5), I(4, 6)});
  check(t, 2, {I(1, 5)});
  assert(!t.erase(I(2, 3)) && t.size() == 5);

  // Empty it again; queries must stay correct while maxHi shrinks.
  assert(t.erase(I(1, 5)) && t.erase(I(4, 6)) && t.erase(I(8, 9)));
  assert(t.erase(I(9, 9)) && t.erase(I(10, 12)));
  assert(t.empty() && t.size() == 0);
  check(t, 1, {});
  check(t, 9, {});
  check(t, 12, {});

  // Cross-check against brute force on a larger mixed set.
  std::vector<Interval> ref;
  for (int lo = 0; lo <= 18; lo += 3)
    for (int len = 1; len <= 7; len += 2) {
      ref.push_back(I(lo, lo + len));
      t.insert(I(lo, lo + len));
    }
  assert(t.size() == ref.size());
  for (int p = -2; p <= 28; ++p) {
    std::vector<Interval> want;
    for (const Interval& iv : ref)
      if (iv.lo <= p && p <= iv.hi) want.push_back(iv);
    std::sort(want.begin(), want.end());
    if (t.query(p) != want) { std::cerr << "mismatch at " << p << '\n'; assert(false); }
  }

  std::cout << "all tests passed\n";
  return 0;
}
