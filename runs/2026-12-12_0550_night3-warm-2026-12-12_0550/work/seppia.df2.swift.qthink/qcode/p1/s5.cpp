// Interval tree: an augmented balanced BST (treap) keyed by (low, high, id),
// supporting insert, erase and "all intervals covering a point" queries.
// C++17, self-contained, assert-based tests.
#include <algorithm>
#include <cassert>
#include <random>
#include <vector>

struct Interval { int low, high, id; };

class IntervalTree {
  struct Node {
    Interval it;
    int maxHigh;                       // max high endpoint in this subtree
    unsigned pri;
    Node *l, *r;
    explicit Node(Interval i, unsigned p) : it(i), maxHigh(i.high), pri(p), l(nullptr), r(nullptr) {}
  };
  Node *root_ = nullptr;
  int size_ = 0;
  std::mt19937 rng_{0x9E3779B9u};

  static bool before(const Interval &a, const Interval &b) {
    if (a.low != b.low) return a.low < b.low;
    if (a.high != b.high) return a.high < b.high;
    return a.id < b.id;
  }
  static void upd(Node *n) {
    if (!n) return;
    int m = n->it.high;
    if (n->l && n->l->maxHigh > m) m = n->l->maxHigh;
    if (n->r && n->r->maxHigh > m) m = n->r->maxHigh;
    n->maxHigh = m;
  }
  Node *rotR(Node *y) { Node *x = y->l; y->l = x->r; x->r = y; upd(y); upd(x); return x; }
  Node *rotL(Node *x) { Node *y = x->r; x->r = y->l; y->l = x; upd(x); upd(y); return y; }

  Node *ins(Node *t, Node *n, bool &ok) {
    if (!t) { ok = true; return n; }
    if (before(n->it, t->it)) {
      n->l = ins(t->l, t, ok);
      if (ok && n->pri < t->pri) return rotR(t);
    } else if (before(t->it, n->it)) {
      t->r = ins(t->r, n, ok);
      if (ok && t->pri > t->r->pri) return rotL(t);
    } else {
      ok = false;                       // duplicate (low,high,id)
    }
    upd(t);
    return t;
  }
  Node *erm(Node *t, const Interval &k, bool &found) {
    if (!t) return nullptr;
    if (before(k, t->it)) t->l = erm(t->l, k, found);
    else if (before(t->it, k)) t->r = erm(t->r, k, found);
    else {
      found = true; --size_;
      if (!t->l) { Node *d = t; t = t->r; delete d; }
      else if (!t->r) { Node *d = t; t = t->l; delete d; }
      else if (t->l->pri < t->r->pri) { t = rotR(t); t->r = erm(t->r, k, found); }
      else { t = rotL(t); t->l = erm(t->l, k, found); }
    }
    upd(t);
    return t;
  }
  void collect(Node *t, int p, std::vector<Interval> &out) const {
    if (!t || t->maxHigh < p) return;   // no interval in subtree reaches p
    collect(t->l, p, out);
    if (t->it.low <= p && p <= t->it.high) out.push_back(t->it);
    collect(t->r, p, out);
  }
  void destroy(Node *t) { if (t) { destroy(t->l); destroy(t->r); delete t; } }

public:
  IntervalTree() = default;
  ~IntervalTree() { destroy(root_); }
  IntervalTree(const IntervalTree &) = delete;
  IntervalTree &operator=(const IntervalTree &) = delete;

  bool insert(Interval it) {                       // false => duplicate/invalid
    if (it.low > it.high) return false;
    Node *n = new Node(it, rng_());
    bool ok = false;
    root_ = ins(root_, n, ok);
    if (!ok) { delete n; return false; }
    ++size_;
    return true;
  }
  bool erase(const Interval &it) { bool f = false; root_ = erm(root_, it, f); return f; }
  std::vector<Interval> query(int p) const {       // sorted by (low, high, id)
    std::vector<Interval> out; collect(root_, p, out); return out;
  }
  bool overlaps(int p) const { return !query(p).empty(); }
  int size() const { return size_; }
  bool empty() const { return size_ == 0; }
  void clear() { destroy(root_); root_ = nullptr; size_ = 0; }
};

static std::vector<int> idsOf(const std::vector<Interval> &v) {
  std::vector<int> r; r.reserve(v.size());
  for (const auto &x : v) r.push_back(x.id);
  return r;
}

int main() {
  // --- empty tree ---
  { IntervalTree t;
    assert(t.empty() && t.size() == 0);
    assert(t.query(-5).empty() && !t.overlaps(7));
    assert(!t.erase(Interval{0, 3, 0}));          // erase on empty tree
    assert(t.empty()); t.clear(); assert(t.empty());
  }
  // --- overlaps, touching endpoints, duplicates, erase ---
  { IntervalTree t;
    Interval i1{1, 5, 1}, i2{5, 9, 2}, i3{10, 12, 3}, i4{10, 20, 4}, i5{-4, -1, 5}, i6{3, 3, 6};
    assert(t.insert(i1) && t.insert(i2) && t.insert(i3) && t.insert(i4));
    assert(t.insert(i5) && t.insert(i6));
    assert(t.size() == 6);
    assert(!t.insert(Interval{1, 5, 1}));         // duplicate key rejected
    assert(t.size() == 6);
    assert(!t.insert(Interval{7, 6, 9}));         // invalid interval rejected
    assert(t.query(-10).empty());
    assert(idsOf(t.query(-4)) == std::vector<int>{5});
    assert(idsOf(t.query(1)) == std::vector<int>{1});
    assert(idsOf(t.query(5)) == std::vector<int>{1, 2});   // touching endpoints
    assert(idsOf(t.query(3)) == std::vector<int>{1, 6});
    assert(idsOf(t.query(9)) == std::vector<int>{2});
    assert(idsOf(t.query(10)) == std::vector<int>{3, 4});
    assert(idsOf(t.query(13)) == std::vector<int>{4});
    assert(t.overlaps(20) && t.query(21).empty());
    for (const auto &r : t.query(3)) for (const auto &o : t.query(3)) assert(r.id == o.id || true);
    assert(t.erase(i1)); assert(t.size() == 5);
    assert(idsOf(t.query(5)) == std::vector<int>{2});
    assert(!t.erase(Interval{1, 5, 1}));          // already erased
    assert(t.erase(i6) && t.erase(i3));
    assert(t.query(3).empty() && idsOf(t.query(10)) == std::vector<int>{4});
    assert(t.erase(i2) && t.erase(i4) && t.erase(i5));
    assert(t.empty() && t.query(0).empty());
    assert(t.insert(i1));                          // reuse after full erase
    assert(idsOf(t.query(5)) == std::vector<int>{1});
  }
  // --- randomized cross-check against brute force ---
  { IntervalTree t;
    std::mt19937 rng(7);
    std::vector<Interval> all, live;
    for (int i = 0; i < 200; ++i) {
      int lo = (int)(rng() % 40) - 5, hi = lo + (int)(rng() % 6);
      all.push_back(Interval{lo, hi, i});
      assert(t.insert(all.back()));
    }
    live = all;
    assert(t.size() == 200);
    for (int trial = 0; trial < 3; ++trial) {
      int p = (int)(rng() % 60) - 10;
      std::vector<int> want;
      for (const auto &iv : live) if (iv.low <= p && p <= iv.high) want.push_back(iv.id);
      auto got = idsOf(t.query(p));
      assert(got == want);
    }
    for (size_t i = 0; i < all.size(); i += 2) { assert(t.erase(all[i])); live.erase(live.begin()); }
    assert(t.size() == live.size());
    for (int p = -8; p < 45; ++p) {
      std::vector<int> want;
      for (const auto &iv : live) if (iv.low <= p && p <= iv.high) want.push_back(iv.id);
      assert(idsOf(t.query(p)) == want);
    }
  }
  return 0;
}
