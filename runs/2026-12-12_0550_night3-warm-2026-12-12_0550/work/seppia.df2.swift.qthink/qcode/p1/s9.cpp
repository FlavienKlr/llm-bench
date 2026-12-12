// Interval tree: AVL keyed on the interval start, augmented with the maximum
// end value of every subtree.  Closed intervals: [lo,hi] overlaps point p iff
// lo <= p <= hi.  Supports insert, erase and point queries.
#include <algorithm>
#include <cassert>
#include <climits>
#include <cstddef>
#include <iostream>
#include <vector>

struct Interval {
  int lo, hi;
};

class IntervalTree {
 public:
  IntervalTree() = default;
  ~IntervalTree() { destroy(root_); }
  IntervalTree(const IntervalTree&) = delete;
  IntervalTree& operator=(const IntervalTree&) = delete;

  void clear() { destroy(root_); root_ = nullptr; n_ = 0; }
  std::size_t size() const { return n_; }
  bool empty() const { return n_ == 0; }
  void insert(Interval iv) { root_ = ins(root_, iv); ++n_; }
  bool erase(Interval iv) {
    bool found = false;
    root_ = erase(root_, iv, found);
    if (found) --n_;
    return found;
  }
  template <class F>
  void queryPoint(int p, F f) const { collect(root_, p, f); }

 private:
  struct Node {
    Interval iv;
    int maxHi, h;
    Node *l, *r;
    explicit Node(Interval i) : iv(i), maxHi(i.hi), h(1), l(nullptr), r(nullptr) {}
  };
  Node *root_ = nullptr;
  std::size_t n_ = 0;

  static int ht(Node *x) { return x ? x->h : 0; }
  static int mx(Node *x) { return x ? x->maxHi : INT_MIN; }
  static int bf(Node *x) { return ht(x->l) - ht(x->r); }
  static void pull(Node *x) {
    x->maxHi = std::max(x->iv.hi, std::max(mx(x->l), mx(x->r)));
    x->h = 1 + std::max(ht(x->l), ht(x->r));
  }
  static Node *rotR(Node *y) { Node *x = y->l; y->l = x->r; x->r = y; pull(y); pull(x); return x; }
  static Node *rotL(Node *x) { Node *y = x->r; x->r = y->l; y->l = x; pull(x); pull(y); return y; }
  static Node *balance(Node *z) {
    pull(z);
    int b = bf(z);
    if (b > 1) { if (bf(z->l) < 0) z->l = rotL(z->l); return rotR(z); }
    if (b < -1) { if (bf(z->r) > 0) z->r = rotR(z->r); return rotL(z); }
    return z;
  }
  static bool before(Interval a, Interval b) {
    return a.lo != b.lo ? a.lo < b.lo : a.hi < b.hi;
  }
  static Node *ins(Node *x, Interval iv) {
    if (!x) return new Node(iv);
    if (before(iv, x->iv)) x->l = ins(x->l, iv); else x->r = ins(x->r, iv);
    return balance(x);
  }
  static void destroy(Node *x) { if (x) { destroy(x->l); destroy(x->r); delete x; } }
  static Node *eraseMin(Node *x) {
    if (!x->l) { Node *r = x->r; delete x; return r; }
    x->l = eraseMin(x->l);
    return balance(x);
  }
  static Node *removeNode(Node *x) {
    if (!x->l || !x->r) { Node *c = x->l ? x->l : x->r; delete x; return c; }
    Node *s = x->r;
    while (s->l) s = s->l;
    x->iv = s->iv;
    x->r = eraseMin(x->r);
    return x;
  }
  static Node *erase(Node *x, Interval iv, bool &found) {
    if (!x) return nullptr;
    if (before(iv, x->iv)) x->l = erase(x->l, iv, found);
    else if (before(x->iv, iv)) x->r = erase(x->r, iv, found);
    else { found = true; x = removeNode(x); }
    return x ? balance(x) : nullptr;
  }
  template <class F>
  static void collect(Node *x, int p, const F &f) {
    if (!x || mx(x) < p) return;                 // whole subtree ends before p
    collect(x->l, p, f);
    if (x->iv.lo <= p && p <= x->iv.hi) f(x->iv);
    if (x->iv.lo <= p) collect(x->r, p, f);     // right subtree starts <= p
  }
};

static int countAt(const IntervalTree &t, int p) {
  int c = 0;
  t.queryPoint(p, [&c](const Interval &) { ++c; });
  return c;
}

static void checkPoint(const IntervalTree &t, const std::vector<Interval> &ref, int p) {
  auto cmp = [](const Interval &a, const Interval &b) {
    return a.lo != b.lo ? a.lo < b.lo : a.hi < b.hi;
  };
  std::vector<Interval> got, want;
  t.queryPoint(p, [&got](const Interval &iv) { got.push_back(iv); });
  for (Interval iv : ref)
    if (iv.lo <= p && p <= iv.hi) want.push_back(iv);
  std::sort(got.begin(), got.end(), cmp);
  std::sort(want.begin(), want.end(), cmp);
  assert(got == want);
}

int main() {
  // ---- empty tree ----
  IntervalTree t;
  assert(t.empty() && t.size() == 0);
  assert(countAt(t, 0) == 0);
  assert(countAt(t, 100) == 0);
  assert(!t.erase({42, 42}));
  assert(t.size() == 0);

  // ---- overlaps and touching endpoints ----
  t.insert({10, 20});
  t.insert({1, 5});
  t.insert({3, 7});
  t.insert({22, 30});
  t.insert({4, 4});
  assert(t.size() == 5);
  assert(countAt(t, 4) == 3);    // [1,5], [3,7], [4,4]
  assert(countAt(t, 0) == 0);
  assert(countAt(t, 9) == 0);    // gap 8..9
  assert(countAt(t, 10) == 1);   // closed start
  assert(countAt(t, 20) == 1);   // closed end
  assert(countAt(t, 21) == 0);
  t.insert({20, 25});
  assert(countAt(t, 20) == 2);   // [10,20] and [20,25] touch here
  assert(countAt(t, 25) == 1);

  // ---- erase ----
  assert(t.erase({10, 20}));
  assert(t.size() == 5);
  assert(countAt(t, 20) == 1);
  assert(!t.erase({10, 20}));    // already removed
  assert(!t.erase({3, 8}));      // never inserted
  assert(t.size() == 5);
  t.erase({3, 7});
  t.erase({4, 4});
  assert(countAt(t, 4) == 0);
  assert(countAt(t, 5) == 0);
  assert(countAt(t, 15) == 0);   // [10,20] gone
  assert(countAt(t, 22) == 1);
  t.insert({10, 20});            // reuse after deletion
  assert(countAt(t, 12) == 1);
  t.clear();
  assert(t.empty() && countAt(t, 22) == 0);

  // ---- duplicates ----
  IntervalTree d;
  d.insert({2, 6});
  d.insert({2, 6});
  d.insert({2, 6});
  assert(d.size() == 3 && countAt(d, 4) == 3);
  assert(countAt(d, 1) == 0 && countAt(d, 7) == 0);
  assert(d.erase({2, 6}));
  assert(d.size() == 2 && countAt(d, 4) == 2);

  // ---- randomized stress vs brute force ----
  IntervalTree s;
  std::vector<Interval> ref;
  unsigned seed = 12345u;
  auto rnd = [&seed]() { seed = seed * 1664525u + 1013904223u; return seed >> 8; };
  for (int i = 0; i < 300; ++i) {
    int lo = static_cast<int>(rnd() % 60);
    Interval iv{lo, lo + static_cast<int>(rnd() % 12)};
    s.insert(iv);
    ref.push_back(iv);
  }
  assert(s.size() == ref.size());
  for (int p = -5; p <= 80; ++p) checkPoint(s, ref, p);

  std::vector<Interval> keep;
  for (std::size_t i = 0; i < ref.size(); ++i) {
    if (i % 3 == 0) assert(s.erase(ref[i]));
    else keep.push_back(ref[i]);
  }
  assert(s.size() == keep.size());
  ref.swap(keep);
  for (int p = -5; p <= 80; ++p) checkPoint(s, ref, p);

  for (Interval iv : ref) assert(s.erase(iv));
  assert(s.empty());
  for (int p = -5; p <= 80; ++p) assert(countAt(s, p) == 0);
  std::cout << "all tests passed\n";
  return 0;
}
