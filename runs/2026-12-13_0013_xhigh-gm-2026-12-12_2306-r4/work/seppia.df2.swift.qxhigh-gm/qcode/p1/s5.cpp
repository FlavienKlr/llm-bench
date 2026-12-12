// Interval tree: augmented balanced BST (treap) keyed by the low endpoint, where
// each node caches the maximum high endpoint of its subtree.  query(p) returns
// every stored interval [l,h] with l <= p <= h.  Intervals are closed, so [1,3]
// and [3,9] both answer a query for 3 (touching endpoints do overlap).
#include <algorithm>
#include <cassert>
#include <climits>
#include <cstddef>
#include <cstdio>
#include <random>
#include <vector>

struct Interval {
  int lo, hi;
};
inline bool operator==(Interval a, Interval b) { return a.lo == b.lo && a.hi == b.hi; }
inline bool operator<(Interval a, Interval b) { return a.lo != b.lo ? a.lo < b.lo : a.hi < b.hi; }

class IntervalTree {
 public:
  IntervalTree() : root_(nullptr), n_(0), rng_(20240613u) {}

  bool empty() const { return n_ == 0; }
  std::size_t size() const { return n_; }

  void insert(int lo, int hi) {  // duplicates are allowed
    assert(lo <= hi);
    root_ = ins(root_, lo, hi);
    ++n_;
  }

  bool erase(int lo, int hi) {  // removes one copy, false if absent
    bool found = false;
    er(root_, lo, hi, found);
    if (found) --n_;
    return found;
  }

  std::vector<Interval> query(int p) const {
    std::vector<Interval> out;
    qy(root_, p, out);
    return out;
  }

  std::vector<Interval> all() const {
    std::vector<Interval> v;
    collect(root_, v);
    return v;
  }

 private:
  struct Node {
    int lo, hi, maxHi;
    unsigned pri;
    Node *l, *r;
    Node(int a, int b, unsigned p) : lo(a), hi(b), maxHi(b), pri(p), l(nullptr), r(nullptr) {}
  };

  static int hiOf(const Node* t) { return t ? t->maxHi : INT_MIN; }
  static void fix(Node* t) { t->maxHi = std::max(t->hi, std::max(hiOf(t->l), hiOf(t->r))); }
  static Node* rotR(Node* t) { Node* p = t->l; t->l = p->r; p->r = t; fix(t); fix(p); return p; }
  static Node* rotL(Node* t) { Node* p = t->r; t->r = p->l; p->l = t; fix(t); fix(p); return p; }

  Node* ins(Node* t, int lo, int hi) {
    if (!t) return new Node(lo, hi, rng_());
    bool left = lo < t->lo;
    if (left) t->l = ins(t->l, lo, hi);
    else t->r = ins(t->r, lo, hi);
    fix(t);
    if ((left ? t->l : t->r)->pri > t->pri) t = left ? rotR(t) : rotL(t);
    return t;
  }

  void er(Node*& t, int lo, int hi, bool& found) {
    if (!t || found) return;
    if (lo < t->lo) { er(t->l, lo, hi, found); if (found) fix(t); return; }
    if (lo > t->lo) { er(t->r, lo, hi, found); if (found) fix(t); return; }
    if (t->hi != hi) {  // equal low endpoints can sit on both sides
      er(t->l, lo, hi, found);
      if (found) { fix(t); return; }
      er(t->r, lo, hi, found);
      if (found) fix(t);
      return;
    }
    found = true;  // t matches: overwrite it with its in-order successor
    if (!t->r) { Node* d = t; t = t->l; delete d; return; }
    Node* s = t->r;
    while (s->l) s = s->l;
    t->lo = s->lo;
    t->hi = s->hi;
    bool f = false;
    er(t->r, s->lo, s->hi, f);
    assert(f);
    fix(t);
  }

  static void qy(const Node* t, int p, std::vector<Interval>& out) {
    if (!t || t->maxHi < p) return;               // nothing below reaches p
    if (t->lo > p) { qy(t->l, p, out); return; }  // right half starts above p
    qy(t->l, p, out);
    if (p <= t->hi) out.push_back(Interval{t->lo, t->hi});
    qy(t->r, p, out);
  }

  static void collect(const Node* t, std::vector<Interval>& out) {
    if (!t) return;
    collect(t->l, out);
    out.push_back(Interval{t->lo, t->hi});
    collect(t->r, out);
  }

  Node* root_;
  std::size_t n_;
  std::mt19937 rng_;
};

static bool has(const std::vector<Interval>& v, int lo, int hi) {
  return std::any_of(v.begin(), v.end(),
                     [lo, hi](const Interval& x) { return Interval{lo, hi} == x; });
}
static std::vector<Interval> sorted(std::vector<Interval> v) {
  std::sort(v.begin(), v.end());
  return v;
}
static std::vector<Interval> scan(const std::vector<Interval>& ref, int p) {
  std::vector<Interval> e;
  for (const Interval& x : ref)
    if (x.lo <= p && p <= x.hi) e.push_back(x);
  return sorted(e);
}

int main() {
  IntervalTree t;  // (1) empty tree
  assert(t.empty() && t.size() == 0);
  assert(t.query(0).empty() && t.query(-7).empty() && t.query(1 << 20).empty());
  assert(!t.erase(1, 2) && t.all().empty());
  t.insert(0, 0);
  assert(t.size() == 1 && has(t.query(0), 0, 0));
  assert(t.erase(0, 0) && t.empty() && t.query(0).empty());

  t.insert(1, 5); t.insert(2, 3); t.insert(4, 9);  // (2) ordinary overlaps
  assert(t.size() == 3);
  std::vector<Interval> v = t.query(2);
  assert(v.size() == 2 && has(v, 1, 5) && has(v, 2, 3));
  v = t.query(4);
  assert(v.size() == 2 && has(v, 1, 5) && has(v, 4, 9));
  assert(t.query(3).size() == 2 && t.query(5).size() == 2);
  assert(t.query(0).empty() && t.query(10).empty());

  t.erase(1, 5); t.erase(2, 3); t.erase(4, 9);
  t.insert(1, 3); t.insert(3, 5); t.insert(5, 7);  // (3) touching endpoints
  assert(t.query(3).size() == 2 && t.query(5).size() == 2);
  assert(t.query(1).size() == 1 && has(t.query(1), 1, 3));
  assert(t.query(7).size() == 1 && has(t.query(7), 5, 7));
  assert(t.query(2).size() == 1 && has(t.query(4), 3, 5));
  assert(t.query(0).empty() && t.query(8).empty());

  IntervalTree u;  // (4) erase details and duplicates
  u.insert(2, 8); u.insert(2, 8); u.insert(3, 4);
  assert(u.size() == 3 && u.query(4).size() == 3);
  assert(u.erase(2, 8) && u.size() == 2 && u.query(4).size() == 2);
  assert(!u.erase(2, 9) && !u.erase(3, 5) && u.size() == 2);
  assert(u.erase(2, 8) && !u.erase(2, 8) && u.size() == 1);
  assert(u.query(4).size() == 1 && has(u.query(4), 3, 4) && u.query(2).empty());

  std::mt19937 g(99);  // (5) randomized cross-check vs brute force
  std::vector<Interval> ref;
  IntervalTree r;
  for (int i = 0; i < 400; ++i) {
    int a = (int)(g() % 25), b = a + (int)(g() % 5);
    if (g() % 4 == 0 && !ref.empty()) {
      std::size_t k = g() % ref.size();
      assert(r.erase(ref[k].lo, ref[k].hi));
      ref.erase(ref.begin() + (std::ptrdiff_t)k);
    } else {
      r.insert(a, b);
      ref.push_back(Interval{a, b});
    }
  }
  assert(r.size() == ref.size() && sorted(ref) == sorted(r.all()));
  for (int p = -1; p <= 31; ++p) assert(scan(ref, p) == sorted(r.query(p)));
  std::printf("all tests passed\n");
  return 0;
}
