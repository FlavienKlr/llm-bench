// Interval tree: an augmented, height-balanced (AVL) binary search tree over
// inclusive integer intervals [lo,hi].  Each node caches the maximum `hi` of
// its subtree, so a point query prunes any subtree that cannot reach p.
// API: insert(iv), erase(iv) -> true if one occurrence was removed,
// query(p) -> every interval with lo<=p<=hi (ascending), size(), empty().
// main() below holds assert-based self tests.  C++17, no dependencies.
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <iostream>
#include <limits>
#include <random>
#include <vector>

namespace itree {
struct Interval { long long lo = 0, hi = 0; };
inline bool operator<(const Interval& a, const Interval& b) {
  return a.lo != b.lo ? a.lo < b.lo : a.hi < b.hi;
}
inline bool operator==(const Interval& a, const Interval& b) { return !(a < b) && !(b < a); }

class IntervalTree {
public:
  using V = std::vector<Interval>;
  IntervalTree() = default;
  ~IntervalTree() { destroy(root_); }
  IntervalTree(const IntervalTree&) = delete;
  IntervalTree& operator=(const IntervalTree&) = delete;

  void insert(Interval iv) {                    // multiset: duplicates kept
    assert(iv.lo <= iv.hi);
    root_ = insertRec(root_, iv);
    ++size_;
  }
  bool erase(Interval iv) {                     // drop one occurrence
    bool found = false;
    root_ = eraseRec(root_, iv, found);
    if (found) --size_;
    return found;
  }
  bool empty() const { return size_ == 0; }
  std::size_t size() const { return size_; }
  V query(long long p) const { V out; collect(root_, p, out); return out; }

private:
  struct Node {
    Interval iv;
    long long maxHi;   // maximum hi inside this subtree
    int h;             // AVL height
    Node *l, *r;
    explicit Node(Interval i) : iv(i), maxHi(i.hi), h(1), l(nullptr), r(nullptr) {}
  };
  Node* root_ = nullptr;
  std::size_t size_ = 0;
  static constexpr long long NEG = std::numeric_limits<long long>::min();

  static int ht(const Node* n) { return n ? n->h : 0; }
  static long long top(const Node* n) { return n ? n->maxHi : NEG; }
  static void pull(Node* n) {
    n->h = 1 + (ht(n->l) > ht(n->r) ? ht(n->l) : ht(n->r));
    n->maxHi = std::max(n->iv.hi, std::max(top(n->l), top(n->r)));
  }
  static Node* rotLeft(Node* n) { Node* x = n->r; n->r = x->l; x->l = n; pull(n); pull(x); return x; }
  static Node* rotRight(Node* n) { Node* x = n->l; n->l = x->r; x->r = n; pull(n); pull(x); return x; }
  static Node* rebalance(Node* n) {
    pull(n);
    int b = ht(n->l) - ht(n->r);
    if (b > 1) {
      if (ht(n->l->l) < ht(n->l->r)) n->l = rotLeft(n->l);
      return rotRight(n);
    }
    if (b < -1) {
      if (ht(n->r->r) < ht(n->r->l)) n->r = rotRight(n->r);
      return rotLeft(n);
    }
    return n;
  }
  Node* insertRec(Node* n, const Interval& iv) {
    if (!n) return new Node(iv);
    if (iv < n->iv) n->l = insertRec(n->l, iv);
    else n->r = insertRec(n->r, iv);            // equal keys go right
    return rebalance(n);
  }
  Node* eraseRec(Node* n, const Interval& iv, bool& found) {
    if (!n) return nullptr;
    if (iv < n->iv) n->l = eraseRec(n->l, iv, found);
    else if (n->iv < iv) n->r = eraseRec(n->r, iv, found);
    else {
      found = true;
      if (!n->l || !n->r) { Node* keep = n->l ? n->l : n->r; delete n; return keep; }
      Node* s = n->r;                           // in-order successor
      while (s->l) s = s->l;
      n->iv = s->iv;                            // lift it into the victim slot
      n->r = eraseMin(n->r);                    // then splice it away
    }
    return rebalance(n);
  }
  static Node* eraseMin(Node* n) {              // delete the left-most node
    if (!n->l) { Node* d = n; n = n->r; delete d; return n; }
    n->l = eraseMin(n->l);
    return rebalance(n);
  }
  void collect(Node* n, long long p, V& out) const {   // in-order => sorted
    if (!n || n->maxHi < p) return;                    // nothing below reaches p
    if (n->l) collect(n->l, p, out);
    if (n->iv.lo <= p && p <= n->iv.hi) out.push_back(n->iv);
    if (n->iv.lo <= p) collect(n->r, p, out);          // right subtree: lo >= n->iv.lo
  }
  static void destroy(Node* n) {
    if (!n) return;
    destroy(n->l); destroy(n->r); delete n;
  }
};
}  // namespace itree

using itree::Interval;
using itree::IntervalTree;
static Interval mk(long long lo, long long hi) { return Interval{lo, hi}; }
static void same(const IntervalTree::V& got, const std::vector<Interval>& want) {
  assert(got.size() == want.size());
  for (std::size_t i = 0; i < want.size(); ++i) assert(got[i] == want[i]);
}

int main() {
  {  // empty tree
    IntervalTree t;
    assert(t.empty() && t.size() == 0);
    assert(t.query(-1000).empty() && t.query(0).empty() && t.query(1000).empty());
    assert(!t.erase(mk(1, 2)) && t.empty() && t.size() == 0);
  }
  {  // overlaps and touching endpoints (closed intervals)
    IntervalTree t;
    t.insert(mk(1, 3));
    t.insert(mk(3, 5));         // touches [1,3] exactly at the point 3
    t.insert(mk(2, 2));         // degenerate interval inside both neighbours
    t.insert(mk(-4, 0));
    assert(t.size() == 4 && !t.empty());
    same(t.query(-5), {});
    same(t.query(-1), {});
    same(t.query(0), {mk(-4, 0)});
    same(t.query(1), {mk(1, 3)});
    same(t.query(2), {mk(1, 3), mk(2, 2)});
    same(t.query(3), {mk(1, 3), mk(3, 5)});   // both intervals touch point 3
    same(t.query(4), {mk(3, 5)});
    same(t.query(6), {});
  }
  {  // erase: interior node, extreme keys, missing key, empty-out
    IntervalTree t;
    for (int i = 0; i < 10; ++i) t.insert(mk(i, i + 5));
    assert(t.size() == 10);
    same(t.query(5), {mk(0,5),mk(1,6),mk(2,7),mk(3,8),mk(4,9),mk(5,10)});
    assert(t.erase(mk(3, 8)));
    assert(!t.erase(mk(3, 8)));
    assert(t.size() == 9);
    same(t.query(5), {mk(0,5),mk(1,6),mk(2,7),mk(4,9),mk(5,10)});
    assert(t.erase(mk(0, 5)) && t.erase(mk(9, 14)) && t.size() == 7);
    same(t.query(20), {});
    for (int i : {1, 2, 4, 5, 6, 7, 8}) assert(t.erase(mk(i, i + 5)));
    assert(t.size() == 0 && t.empty() && t.query(5).empty());
  }
  {  // duplicates
    IntervalTree t;
    t.insert(mk(2, 2));
    t.insert(mk(1, 3));
    t.insert(mk(2, 2));
    same(t.query(2), {mk(1,3), mk(2,2), mk(2,2)});
    assert(t.erase(mk(2, 2)) && t.size() == 2);
    same(t.query(2), {mk(1, 3), mk(2, 2)});
  }
  {  // randomized cross-check against a brute-force vector
    std::mt19937 rng(20240607u);
    IntervalTree t;
    std::vector<Interval> ref;
    for (int step = 0; step < 4000; ++step) {
      long long a = static_cast<long long>(rng() % 25) - 10;
      long long b = a + static_cast<long long>(rng() % 8);
      if (!ref.empty() && rng() % 3 == 0) {
        std::size_t k = rng() % ref.size();
        assert(t.erase(ref[k]));
        ref.erase(ref.begin() + static_cast<std::ptrdiff_t>(k));
      } else {
        t.insert(mk(a, b));
        ref.push_back(mk(a, b));
      }
      assert(t.size() == ref.size());
    }
    for (long long p = -12; p <= 3; ++p) {
      std::vector<Interval> want;
      for (const Interval& x : ref) if (x.lo <= p && p <= x.hi) want.push_back(x);
      std::sort(want.begin(), want.end());
      same(t.query(p), want);
    }
  }
  std::cout << "all interval-tree tests passed\n";
  return 0;
}
