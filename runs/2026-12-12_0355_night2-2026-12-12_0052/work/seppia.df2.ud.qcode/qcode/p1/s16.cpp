#include <algorithm>
#include <cassert>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

struct Interval {
  int lo, hi;
  bool operator<(const Interval& o) const { return lo < o.lo; }
};

struct Node {
  Interval iv;
  int maxHi;
  int sz;
  std::unique_ptr<Node> l, r;
  Node(Interval iv) : iv(iv), maxHi(iv.hi), sz(1) {}
};

static int sz(const Node* n) { return n ? n->sz : 0; }
static int mx(const Node* n) { return n ? n->maxHi : -1; }

static void pull(Node* n) {
  n->sz = 1 + sz(n->l.get()) + sz(n->r.get());
  n->maxHi = std::max({n->iv.hi, mx(n->l.get()), mx(n->r.get())});
}

static bool overlap(const Interval& a, const Interval& b) {
  return a.lo <= b.hi && b.lo <= a.hi;
}

class IntervalTree {
  std::unique_ptr<Node> root_;
  std::unique_ptr<Node> insert(std::unique_ptr<Node> nd, const Interval& iv) {
    if (!nd) return std::make_unique<Node>(iv);
    int k = nd->iv.lo;
    if (iv.lo <= k)
      nd->l = insert(std::move(nd->l), iv);
    else
      nd->r = insert(std::move(nd->r), iv);
    pull(nd.get());
    return nd;
  }
  std::unique_ptr<Node> erase(std::unique_ptr<Node> nd, const Interval& iv) {
    if (!nd) return nullptr;
    if (nd->iv.lo == iv.lo && nd->iv.hi == iv.hi) {
      if (!nd->l) return std::move(nd->r);
      if (!nd->r) return std::move(nd->l);
      Node* succ = nd->r.get();
      while (succ->l) succ = succ->l.get();
      nd->iv = succ->iv;
      nd->r = erase(std::move(nd->r), succ->iv);
    } else if (iv.lo <= nd->iv.lo) {
      nd->l = erase(std::move(nd->l), iv);
    } else {
      nd->r = erase(std::move(nd->r), iv);
    }
    if (nd) pull(nd.get());
    return nd;
  }
  void query(const Node* nd, int pt, std::vector<Interval>& out) const {
    if (!nd) return;
    if (nd->iv.lo <= pt && pt <= nd->iv.hi)
      out.push_back(nd->iv);
    bool left = nd->l && (nd->l->iv.lo <= pt || mx(nd->l.get()) >= pt);
    bool right = nd->r && (nd->r->iv.lo <= pt || mx(nd->r.get()) >= pt);
    if (left && !nd->iv.lo <= pt) query(nd->l.get(), pt, out);
    if (right) query(nd->r.get(), pt, out);
    if (left && nd->iv.lo <= pt) { /* already visited above */ }
    else if (left) query(nd->l.get(), pt, out);
    if (right && nd->iv.lo <= pt) { /* already visited */ }
  }

 public:
  void insert(const Interval& iv) { root_ = insert(std::move(root_), iv); }
  void erase(const Interval& iv) { root_ = erase(std::move(root_), iv); }
  std::vector<Interval> query(int pt) const {
    std::vector<Interval> out;
    const Node* nd = root_.get();
    while (nd) {
      if (nd->iv.lo <= pt && pt <= nd->iv.hi) out.push_back(nd->iv);
      if (nd->l && (nd->l->iv.lo <= pt || mx(nd->l.get()) >= pt))
        query(nd->l.get(), pt, out);
      if (nd->r && (nd->r->iv.lo <= pt || mx(nd->r.get()) >= pt))
        query(nd->r.get(), pt, out);
      break;
    }
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
  }
  int size() const { return sz(root_.get()); }
};

// Correct query: collect all intervals [lo,hi] where lo<=pt<=hi using full traversal
class IntervalTreeQ {
  std::unique_ptr<Node> root_;
  void insert(Node*& nd, const Interval& iv) {
    if (!nd) { nd = std::make_unique<Node>(iv); return; }
    if (iv.lo <= nd->iv.lo) insert(nd->l, iv);
    else insert(nd->r, iv);
    pull(nd);
  }
  void erase(Node*& nd, const Interval& iv) {
    if (!nd) return;
    if (nd->iv.lo == iv.lo && nd->iv.hi == iv.hi) {
      if (!nd->l && !nd->r) { nd.reset(); return; }
      if (!nd->l) { nd = std::move(nd->r); return; }
      if (!nd->r) { nd = std::move(nd->l); return; }
      Node* s = nd->r.get();
      while (s->l) s = s->l.get();
      nd->iv = s->iv;
      erase(nd->r, s->iv);
    } else if (iv.lo <= nd->iv.lo) {
      erase(nd->l, iv);
    } else {
      erase(nd->r, iv);
    }
    if (nd) pull(nd);
  }
  void collect(const Node* nd, int pt, std::vector<Interval>& out) const {
    if (!nd) return;
    if (overlap(nd->iv, {pt, pt}))
      out.push_back(nd->iv);
    bool lprune = nd->l && (nd->l->iv.lo <= pt || mx(nd->l.get()) >= pt);
    if (lprune) collect(nd->l.get(), pt, out);
    bool rprune = nd->r && nd->r->iv.lo <= pt;
    if (rprune) collect(nd->r.get(), pt, out);
  }

 public:
  void insert(const Interval& iv) { insert(root_, iv); }
  void erase(const Interval& iv) { erase(root_, iv); }
  std::vector<Interval> query(int pt) const {
    std::vector<Interval> out;
    collect(root_.get(), pt, out);
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
  }
  int size() const { return sz(root_.get()); }
};

int main() {
  // Empty tree
  {
    IntervalTreeQ t;
    assert(t.size() == 0);
    assert(t.query(5).empty());
  }

  // Basic overlaps
  {
    IntervalTreeQ t;
    t.insert({1, 5});
    t.insert({3, 8});
    t.insert({10, 15});
    t.insert({6, 9});
    assert(t.size() == 4);

    auto q0 = t.query(0);
    assert(q0.empty());

    auto q1 = t.query(1);
    assert(q1.size() == 1);
    assert(q1[0].lo == 1 && q1[0].hi == 5);

    auto q4 = t.query(4);
    assert(q4.size() == 2);  // [1,5] and [3,8]

    auto q7 = t.query(7);
    assert(q7.size() == 2);  // [3,8] and [6,9]

    auto q12 = t.query(12);
    assert(q12.size() == 1);
    assert(q12[0].lo == 10 && q12[0].hi == 15);

    auto q16 = t.query(16);
    assert(q16.empty());
  }

  // Touching endpoints
  {
    IntervalTreeQ t;
    t.insert({1, 5});
    t.insert({5, 10});
    t.insert({10, 20});

    auto q5 = t.query(5);
    assert(q5.size() == 2);  // [1,5] and [5,10] touch at 5

    auto q10 = t.query(10);
    assert(q10.size() == 2);  // [5,10] and [10,20] touch at 10

    auto q0 = t.query(0);
    assert(q0.empty());

    auto q20 = t.query(20);
    assert(q20.size() == 1);
    assert(q20[0].lo == 10 && q20[0].hi == 20);

    auto q21 = t.query(21);
    assert(q21.empty());
  }

  // Erase
  {
    IntervalTreeQ t;
    t.insert({1, 5});
    t.insert({3, 8});
    t.insert({7, 12});
    t.insert({10, 15});
    assert(t.size() == 4);

    t.erase({3, 8});
    assert(t.size() == 3);

    auto q4 = t.query(4);
    assert(q4.size() == 1);  // only [1,5]
    assert(q4[0].lo == 1 && q4[0].hi == 5);

    auto q7 = t.query(7);
    assert(q7.size() == 2);  // [1,5] no; [7,12] yes; but 4 not in [1,5]
    // Actually at pt=7: [7,12] overlaps. [1,5] does not (5<7). [10,15] no.
    assert(q7.size() == 1);
    assert(q7[0].lo == 7 && q7[0].hi == 12);

    t.erase({7, 12});
    assert(t.size() == 2);

    t.erase({1, 5});
    assert(t.size() == 1);

    t.erase({10, 15});
    assert(t.size() == 0);
    assert(t.query(5).empty());
  }

  // Erase non-existent interval
  {
    IntervalTreeQ t;
    t.insert({2, 4});
    t.erase({1, 3});  // not present, should not crash
    assert(t.size() == 1);
    auto q = t.query(3);
    assert(q.size() == 1);
  }

  // Single-element tree
  {
    IntervalTreeQ t;
    t.insert({5, 5});  // point interval
    auto q5 = t.query(5);
    assert(q5.size() == 1);
    auto q4 = t.query(4);
    assert(q4.empty());
    auto q6 = t.query(6);
    assert(q6.empty());
    t.erase({5, 5});
    assert(t.size() == 0);
  }

  std::cout << "All tests passed.\n";
}
