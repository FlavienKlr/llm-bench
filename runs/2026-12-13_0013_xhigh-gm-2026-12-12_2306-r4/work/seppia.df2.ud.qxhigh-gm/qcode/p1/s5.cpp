// Interval tree: an augmented BST keyed on the low endpoint. Supports insert,
// erase and point queries. Intervals are closed [lo, hi], so two intervals
// that touch at an endpoint both overlap that endpoint. erase removes all
// copies of an interval.
#include <algorithm>
#include <cassert>
#include <iostream>
#include <random>
#include <vector>

struct Interval {
  long long lo, hi;
};
inline bool operator==(const Interval& a, const Interval& b) {
  return a.lo == b.lo && a.hi == b.hi;
}
inline bool operator<(const Interval& a, const Interval& b) {
  return a.lo < b.lo || (a.lo == b.lo && a.hi < b.hi);
}

class IntervalTree {
 public:
  IntervalTree() = default;
  ~IntervalTree() { clear(); }
  IntervalTree(const IntervalTree&) = delete;
  IntervalTree& operator=(const IntervalTree&) = delete;

  void insert(long long lo, long long hi) {
    assert(lo <= hi);
    root_ = insertRec(root_, Interval{lo, hi});
    ++size_;
  }

  void erase(long long lo, long long hi) {  // removes every copy of [lo, hi]
    std::size_t removed = 0;
    root_ = eraseRec(root_, lo, hi, removed);
    size_ -= removed;
  }

  // Every interval [l, h] with l <= p <= h, sorted by (lo, hi).
  std::vector<Interval> query(long long p) const {
    std::vector<Interval> out;
    collect(root_, p, out);
    std::sort(out.begin(), out.end());
    return out;
  }

  std::size_t size() const { return size_; }
  bool empty() const { return size_ == 0; }
  void clear() { destroy(root_); root_ = nullptr; size_ = 0; }

 private:
  struct Node {
    Interval iv;
    long long maxHi;  // largest hi stored in this subtree
    Node* left = nullptr;
    Node* right = nullptr;
    explicit Node(Interval i) : iv(i), maxHi(i.hi) {}
  };
  Node* root_ = nullptr;
  std::size_t size_ = 0;

  static void pullUp(Node* x) {
    long long m = x->iv.hi;
    if (x->left) m = std::max(m, x->left->maxHi);
    if (x->right) m = std::max(m, x->right->maxHi);
    x->maxHi = m;
  }
  static void destroy(Node* x) {
    if (x) { destroy(x->left); destroy(x->right); delete x; }
  }
  static Node* insertRec(Node* x, Interval iv) {
    if (!x) return new Node(iv);
    if (iv.lo < x->iv.lo) x->left = insertRec(x->left, iv);
    else x->right = insertRec(x->right, iv);  // ties and duplicates go right
    pullUp(x);
    return x;
  }
  static Node* eraseRec(Node* x, long long lo, long long hi,
                        std::size_t& removed) {
    if (!x) return nullptr;
    if (lo < x->iv.lo) {
      x->left = eraseRec(x->left, lo, hi, removed);
    } else if (lo > x->iv.lo) {
      x->right = eraseRec(x->right, lo, hi, removed);
    } else {  // intervals with this lo live at x or in its right subtree
      if (x->iv.hi == hi) x = removeNode(x, removed);
      if (x) x->right = eraseRec(x->right, lo, hi, removed);
    }
    if (x) pullUp(x);
    return x;
  }
  static Node* removeNode(Node* x, std::size_t& removed) {
    ++removed;
    if (!x->left) { Node* r = x->right; delete x; return r; }
    if (!x->right) { Node* l = x->left; delete x; return l; }
    Node* s = x->right;  // in-order successor takes over x's slot
    while (s->left) s = s->left;
    x->iv = s->iv;
    x->right = eraseMin(x->right);
    return x;
  }
  static Node* eraseMin(Node* x) {
    if (!x->left) { Node* r = x->right; delete x; return r; }
    x->left = eraseMin(x->left);
    pullUp(x);
    return x;
  }
  static void collect(const Node* x, long long p, std::vector<Interval>& out) {
    if (!x || x->maxHi < p) return;  // nothing in this subtree reaches p
    collect(x->left, p, out);
    if (x->iv.lo <= p) {
      if (p <= x->iv.hi) out.push_back(x->iv);
      collect(x->right, p, out);  // right subtree holds lo >= x->iv.lo
    }
  }
};

using IV = std::vector<Interval>;

int main() {
  // Empty tree.
  IntervalTree t;
  assert(t.empty() && t.size() == 0);
  assert(t.query(-3).empty() && t.query(100).empty());
  t.erase(5, 9);  // safe no-op
  assert(t.empty());

  // Single interval: interior and both endpoints.
  t.insert(2, 5);
  assert(t.size() == 1 && !t.empty());
  assert(t.query(1).empty() && t.query(6).empty());
  assert(t.query(2) == IV{{2, 5}} && t.query(4) == IV{{2, 5}});
  assert(t.query(5) == IV{{2, 5}});

  // Overlaps and touching endpoints.
  t.insert(1, 3);
  t.insert(3, 5);
  t.insert(5, 7);
  t.insert(4, 4);  // degenerate point interval
  assert(t.size() == 5);
  assert(t.query(0).empty() && t.query(8).empty());
  assert(t.query(3) == IV{{1, 3}, {2, 5}, {3, 5}});  // touch at 3
  assert(t.query(4) == IV{{2, 5}, {3, 5}, {4, 4}});
  assert(t.query(5) == IV{{2, 5}, {3, 5}, {5, 7}});  // touch at 5
  assert(t.query(6) == IV{{5, 7}});

  // Erase: root with two children, then leaves; missing-interval erase.
  t.erase(2, 5);
  assert(t.size() == 4);
  assert(t.query(2) == IV{{1, 3}} && t.query(4) == IV{{3, 5}, {4, 4}});
  t.erase(3, 5);
  t.erase(5, 7);
  assert(t.size() == 2);
  assert(t.query(3) == IV{{1, 3}} && t.query(4) == IV{{4, 4}});
  t.erase(99, 100);
  assert(t.size() == 2);

  // Duplicate intervals: two copies query as two hits; erase removes both.
  t.insert(10, 12);
  t.insert(10, 12);
  assert(t.size() == 4);
  assert(t.query(11) == IV{{10, 12}, {10, 12}});
  t.erase(10, 12);
  assert(t.size() == 2 && t.query(11).empty());

  // Randomized cross-check against a brute-force vector.
  std::mt19937 rng(20240517);
  IntervalTree r;
  IV naive;
  for (int step = 0; step < 3000; ++step) {
    if (step % 3 == 2 && !naive.empty()) {
      Interval victim = naive[rng() % naive.size()];
      r.erase(victim.lo, victim.hi);
      naive.erase(std::remove_if(naive.begin(), naive.end(),
                                 [&](const Interval& v) { return v == victim; }),
                  naive.end());
    } else {
      long long lo = static_cast<long long>(rng() % 40);
      long long hi = lo + static_cast<long long>(rng() % 10);
      r.insert(lo, hi);
      naive.push_back(Interval{lo, hi});
    }
    if (step % 7 == 0) {
      long long p = static_cast<long long>(rng() % 60);
      IV want;
      for (const Interval& v : naive)
        if (v.lo <= p && p <= v.hi) want.push_back(v);
      std::sort(want.begin(), want.end());
      assert(r.query(p) == want);
      assert(r.size() == naive.size());
    }
  }
  r.clear();
  assert(r.empty() && r.query(20).empty());

  std::cout << "all tests passed\n";
}
