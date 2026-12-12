// Interval tree in C++17: insert, erase and point-stabbing queries.
// Backed by a treap keyed on (lo, hi) that is augmented with the maximum
// right endpoint of every subtree, so a query prunes any subtree whose
// max right endpoint is below the query point (O(log n) descent + O(k) hits
// on typical data).  Intervals are closed: [lo, hi]; intervals that merely
// touch (e.g. [1,3] and [3,5]) both contain the shared endpoint.
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <random>
#include <tuple>
#include <vector>

struct Interval {
  int lo, hi;
};
inline bool operator<(const Interval& a, const Interval& b) {
  return std::tie(a.lo, a.hi) < std::tie(b.lo, b.hi);
}
inline bool operator==(const Interval& a, const Interval& b) {
  return a.lo == b.lo && a.hi == b.hi;
}

namespace itree {

struct Node {
  int lo, hi, maxHi, sz;
  unsigned pri;
  Node *l, *r;
  Node(int lo_, int hi_, unsigned p)
      : lo(lo_), hi(hi_), maxHi(hi_), sz(1), pri(p), l(nullptr), r(nullptr) {}
};

inline int maxHiOf(const Node* n) { return n ? n->maxHi : INT32_MIN; }
inline void pull(Node* n) {
  n->maxHi = std::max(n->hi, std::max(maxHiOf(n->l), maxHiOf(n->r)));
  n->sz = 1 + (n->l ? n->l->sz : 0) + (n->r ? n->r->sz : 0);
}
inline Node* rotR(Node* y) { Node* x = y->l; y->l = x->r; x->r = y; pull(y); pull(x); return x; }
inline Node* rotL(Node* x) { Node* y = x->r; x->r = y->l; y->l = x; pull(x); pull(y); return y; }

class IntervalTree {
 public:
  IntervalTree() = default;
  IntervalTree(const IntervalTree&) = delete;
  IntervalTree& operator=(const IntervalTree&) = delete;
  ~IntervalTree() { clear(); }

  bool insert(Interval iv) { assert(iv.lo <= iv.hi); root_ = ins(root_, iv); return true; }
  // Removes one stored copy of iv; returns false when iv is not present.
  bool erase(Interval iv) { hit_ = false; root_ = eraseRec(root_, iv); return hit_; }
  // Appends every stored interval with lo <= p <= hi, in (lo, hi) order.
  void query(int p, std::vector<Interval>& out) const { qrec(root_, p, out); }
  bool contains(int p) const {
    std::vector<Interval> v;
    qrec(root_, p, v);
    return !v.empty();
  }
  int size() const { return root_ ? root_->sz : 0; }
  bool empty() const { return size() == 0; }
  void clear() { destroy(root_); root_ = nullptr; }

 private:
  Node* root_ = nullptr;
  bool hit_ = false;
  std::mt19937 rng_{std::random_device{}()};

  static void destroy(Node* n) { if (n) { destroy(n->l); destroy(n->r); delete n; } }

  Node* ins(Node* t, Interval iv) {
    if (!t) return new Node(iv.lo, iv.hi, rng_());
    if (std::tie(iv.lo, iv.hi) < std::tie(t->lo, t->hi)) {
      t->l = ins(t->l, iv);
      if (t->l->pri > t->pri) t = rotR(t);
    } else {
      t->r = ins(t->r, iv);
      if (t->r->pri > t->pri) t = rotL(t);
    }
    pull(t);
    return t;
  }

  Node* eraseRec(Node* t, Interval iv) {
    if (!t) return nullptr;
    if (std::tie(iv.lo, iv.hi) < std::tie(t->lo, t->hi)) {
      t->l = eraseRec(t->l, iv);
    } else if (std::tie(t->lo, t->hi) < std::tie(iv.lo, iv.hi)) {
      t->r = eraseRec(t->r, iv);
    } else if (!t->l) { Node* r = t->r; delete t; hit_ = true; return r; }
    else if (!t->r) { Node* l = t->l; delete t; hit_ = true; return l; }
    else if (t->l->pri > t->r->pri) { t = rotR(t); t->r = eraseRec(t->r, iv); }
    else { t = rotL(t); t->l = eraseRec(t->l, iv); }
    pull(t);
    return t;
  }

  void qrec(const Node* t, int p, std::vector<Interval>& out) const {
    if (!t || t->maxHi < p) return;             // nothing here reaches p
    qrec(t->l, p, out);                         // left keys may still reach p
    if (t->lo > p) return;                      // t and all larger keys miss p
    if (t->hi >= p) out.push_back(Interval{t->lo, t->hi});
    qrec(t->r, p, out);
  }
};

}  // namespace itree

using itree::Interval;
using itree::IntervalTree;

static std::vector<Interval> at(const IntervalTree& t, int p) {
  std::vector<Interval> v;
  t.query(p, v);
  return v;
}

int main() {
  {  // empty tree
    IntervalTree t;
    assert(t.empty() && t.size() == 0);
    assert(at(t, 0).empty() && at(t, 42).empty());
    assert(!t.contains(0) && !t.contains(-1000));
    assert(!t.erase({1, 5}));
    assert(t.empty());
  }

  {  // overlaps, touching endpoints, erase
    IntervalTree t;
    assert(t.insert({1, 3}) && t.insert({3, 5}) && t.insert({5, 7}));
    assert(t.insert({2, 2}) && t.insert({-4, 1}));
    assert(t.size() == 5);
    assert(at(t, 1) == (std::vector<Interval>{{-4, 1}, {1, 3}}));  // touch at 1
    assert(at(t, 3) == (std::vector<Interval>{{1, 3}, {3, 5}}));   // touch at 3
    assert(at(t, 5) == (std::vector<Interval>{{3, 5}, {5, 7}}));   // touch at 5
    assert(at(t, -4) == (std::vector<Interval>{{-4, 1}}));
    assert(at(t, 7) == (std::vector<Interval>{{5, 7}}));
    assert(at(t, 0).empty() && at(t, 4).empty());
    assert(t.contains(2) && !t.contains(4) && !t.contains(8));
    assert(t.erase({3, 5}));
    assert(t.size() == 4 && at(t, 3) == (std::vector<Interval>{{1, 3}}));
    assert(!t.erase({4, 4}));  // absent
    assert(t.size() == 4);
    assert(t.erase({5, 7}) && t.erase({-4, 1}) && t.erase({1, 3}) && t.erase({2, 2}));
    assert(t.empty() && !t.contains(3) && at(t, 3).empty());
  }

  {  // duplicates: erase removes exactly one copy
    IntervalTree t;
    for (int i = 0; i < 3; ++i) assert(t.insert({2, 4}));
    assert(t.size() == 3 && at(t, 3).size() == 3);
    assert(t.erase({2, 4}));
    assert(t.size() == 2 && at(t, 3).size() == 2);
    assert(!t.erase({2, 5}));
    t.clear();
    assert(t.empty());
  }

  {  // randomized cross-check against brute force
    std::mt19937 rng(20240607u);
    IntervalTree t;
    std::vector<Interval> ref;
    for (int i = 0; i < 4000; ++i) {
      int lo = static_cast<int>(rng() % 40);
      Interval iv{lo, lo + static_cast<int>(rng() % 12)};
      t.insert(iv);
      ref.push_back(iv);
      if (i % 3 == 0 && !ref.empty()) {
        auto it = ref.begin() + static_cast<long>(rng() % ref.size());
        assert(t.erase(*it));
        ref.erase(it);
      }
      if (i % 500 == 0) assert(t.size() == static_cast<int>(ref.size()));
    }
    assert(t.size() == static_cast<int>(ref.size()));
    for (int p = -3; p <= 55; ++p) {
      std::vector<Interval> want;
      for (const Interval& iv : ref)
        if (iv.lo <= p && p <= iv.hi) want.push_back(iv);
      std::sort(want.begin(), want.end());
      assert(at(t, p) == want);
      assert(t.contains(p) == !want.empty());
    }
    t.clear();
    assert(t.empty());
  }

  std::cout << "all interval-tree tests passed\n";
  return 0;
}
