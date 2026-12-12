// Centered ("hub") interval tree: insert, erase, query(all intervals covering a point).
// C++17, self-contained, verified with plain asserts.
#include <algorithm>
#include <cassert>
#include <climits>
#include <cstddef>
#include <iostream>
#include <memory>
#include <vector>

struct Interval {
  int lo = 0, hi = 0;  // inclusive [lo, hi]
  Interval() = default;
  Interval(int l, int h) : lo(l), hi(h) {}
  bool contains(int p) const { return lo <= p && p <= hi; }
  bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

static bool byStart(const Interval& a, const Interval& b) {
  return a.lo != b.lo ? a.lo < b.lo : a.hi < b.hi;
}

class IntervalTree {
  struct Node {
    int center = 0;                    // splitting point of this node
    int lo = INT_MAX, hi = INT_MIN;    // bounds of the whole subtree (for pruning)
    std::vector<Interval> at;          // intervals that contain center
    std::unique_ptr<Node> lc, rc;      // intervals entirely left / right of center
  };
  std::unique_ptr<Node> root_;
  std::size_t size_ = 0;

  static void refresh(Node& n) {
    int lo = INT_MAX, hi = INT_MIN;
    for (const Interval& iv : n.at) { lo = std::min(lo, iv.lo); hi = std::max(hi, iv.hi); }
    if (n.lc) { lo = std::min(lo, n.lc->lo); hi = std::max(hi, n.lc->hi); }
    if (n.rc) { lo = std::min(lo, n.rc->lo); hi = std::max(hi, n.rc->hi); }
    n.lo = lo; n.hi = hi;
  }

  static std::unique_ptr<Node> build(std::vector<Interval> iv) {  // takes ownership
    if (iv.empty()) return nullptr;
    std::vector<int> pts;
    pts.reserve(iv.size() * 2);
    for (const Interval& x : iv) { pts.push_back(x.lo); pts.push_back(x.hi); }
    std::sort(pts.begin(), pts.end());
    auto n = std::make_unique<Node>();
    n->center = pts[pts.size() / 2];  // an endpoint => inside at least one interval
    std::vector<Interval> L, R;
    for (const Interval& x : iv) {
      if (x.contains(n->center)) n->at.push_back(x);
      else if (x.hi < n->center) L.push_back(x);
      else R.push_back(x);
    }
    n->lc = build(std::move(L));
    n->rc = build(std::move(R));
    refresh(*n);
    return n;
  }

  static void insertImpl(std::unique_ptr<Node>& n, const Interval& iv) {
    if (!n) { n = build(std::vector<Interval>{iv}); return; }
    if (iv.contains(n->center)) { n->at.push_back(iv); refresh(*n); }
    else if (iv.hi < n->center) insertImpl(n->lc, iv);
    else insertImpl(n->rc, iv);
  }

  static void gather(const Node& n, std::vector<Interval>& out) {
    out.insert(out.end(), n.at.begin(), n.at.end());
    if (n.lc) gather(*n.lc, out);
    if (n.rc) gather(*n.rc, out);
  }

  static bool eraseImpl(std::unique_ptr<Node>& n, const Interval& iv) {
    if (!n) return false;
    if (iv.contains(n->center)) {
      if (std::find(n->at.begin(), n->at.end(), iv) == n->at.end()) return false;
      std::vector<Interval> all;
      gather(*n, all);
      all.erase(std::find(all.begin(), all.end(), iv));  // drop exactly one copy
      n = build(std::move(all));                         // rebuild => stays compact
      return true;
    }
    if (iv.hi < n->center) return eraseImpl(n->lc, iv);
    return eraseImpl(n->rc, iv);
  }

  static void queryImpl(const Node* n, int p, std::vector<Interval>& out) {
    if (!n || p < n->lo || p > n->hi) return;
    if (p == n->center) {  // left parts end before center, right parts start after
      out.insert(out.end(), n->at.begin(), n->at.end());
      return;
    }
    for (const Interval& iv : n->at)
      if (iv.contains(p)) out.push_back(iv);
    if (p < n->center) queryImpl(n->lc.get(), p, out);
    else queryImpl(n->rc.get(), p, out);
  }

  static bool ok(const Node* n) {  // structural invariant used by the tests
    if (!n) return true;
    if (n->at.empty()) return false;
    for (const Interval& iv : n->at)
      if (!iv.contains(n->center)) return false;
    if (n->lc && !(n->lc->hi < n->center)) return false;
    if (n->rc && !(n->rc->lo > n->center)) return false;
    return ok(n->lc.get()) && ok(n->rc.get());
  }

 public:
  void insert(Interval iv) { insertImpl(root_, iv); ++size_; }
  bool erase(const Interval& iv) {
    if (!eraseImpl(root_, iv)) return false;
    --size_;
    return true;
  }
  std::vector<Interval> query(int p) const {  // sorted, may contain duplicates
    std::vector<Interval> out;
    queryImpl(root_.get(), p, out);
    std::sort(out.begin(), out.end(), byStart);
    return out;
  }
  std::size_t size() const { return size_; }
  bool empty() const { return size_ == 0; }
  void clear() { root_.reset(); size_ = 0; }
  bool consistent() const { return ok(root_.get()); }
};

int main() {
  // 1) empty tree
  {
    IntervalTree t;
    assert(t.empty() && t.size() == 0);
    assert(t.query(-5).empty() && t.query(0).empty());
    assert(!t.erase(Interval(1, 2)));
    t.insert(Interval(5, 5));
    assert(t.erase(Interval(5, 5)) && t.empty());
    assert(t.query(5).empty());
    t.clear();
    assert(t.empty() && t.query(5).empty());
  }

  // 2) overlaps, touching endpoints, duplicates, nesting, erase
  IntervalTree t;
  t.insert(Interval(1, 3));
  t.insert(Interval(3, 5));
  t.insert(Interval(10, 12));
  assert(t.query(0).empty() && t.query(9).empty() && t.query(13).empty());  // gap
  auto q3 = t.query(3);
  assert(q3.size() == 2 && q3[0] == Interval(1, 3) && q3[1] == Interval(3, 5));
  assert(t.query(1).size() == 1 && t.query(5).size() == 1);  // endpoints inclusive
  t.insert(Interval(11, 11));
  assert(t.query(11).size() == 2);                            // point interval
  assert(t.erase(Interval(11, 11)) && t.query(11).size() == 1);
  assert(!t.erase(Interval(11, 11)));                         // already gone
  t.insert(Interval(0, 100));
  t.insert(Interval(20, 30));
  assert(t.query(25).size() == 2 && t.query(4).size() == 2);  // nested / overlapping
  assert(t.consistent());
  for (Interval iv : {Interval(0, 100), Interval(20, 30), Interval(1, 3),
                      Interval(3, 5), Interval(10, 12)}) {
    assert(t.erase(iv) && t.consistent());
  }
  assert(t.empty() && t.query(3).empty());
  t.insert(Interval(-7, -3));                                 // reusable after drain
  assert(t.query(-5).size() == 1 && t.query(-8).empty());

  // 3) randomized stress against a brute-force reference
  IntervalTree st;
  std::vector<Interval> ref;
  unsigned s = 20240607u;
  auto rnd = [&]() { s = s * 1664525u + 1013904223u; return (s >> 8) & 0xFFFFFFu; };
  for (int step = 0; step < 2500; ++step) {
    int lo = (int)(rnd() % 50) - 10, hi = (int)(rnd() % 50) - 10;
    if (lo > hi) std::swap(lo, hi);
    if (ref.empty() || (rnd() & 1u)) {
      st.insert(Interval(lo, hi));
      ref.push_back(Interval(lo, hi));
    } else {
      Interval iv = ref[rnd() % ref.size()];  // guaranteed present
      assert(st.erase(iv));
      ref.erase(std::find(ref.begin(), ref.end(), iv));
    }
    assert(st.size() == ref.size() && st.consistent());
    for (int k = 0; k < 4; ++k) {
      int p = (int)(rnd() % 55) - 12;
      std::vector<Interval> want;
      for (const Interval& iv : ref)
        if (iv.contains(p)) want.push_back(iv);
      std::sort(want.begin(), want.end(), byStart);
      assert(st.query(p) == want);
    }
  }
  std::cout << "all tests passed\n";
  return 0;
}
