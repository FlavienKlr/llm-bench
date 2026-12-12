// Interval tree: augmented balanced BST (treap) keyed by (low, high).
// Each node stores the maximum high endpoint of its subtree; that value
// prunes point queries.  Supports insert, erase and query(point).
// C++17, self-contained; assert-based tests live in main().
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <random>
#include <vector>

struct Interval { long long low, high; };
inline bool operator==(const Interval& a, const Interval& b) {
  return a.low == b.low && a.high == b.high;
}
inline bool operator<(const Interval& a, const Interval& b) {
  return a.low < b.low || (a.low == b.low && a.high < b.high);
}
inline bool keyLess(long long al, long long ah, long long bl, long long bh) {
  return al < bl || (al == bl && ah < bh);
}

class IntervalTree {
 public:
  IntervalTree() = default;
  IntervalTree(const IntervalTree&) = delete;
  IntervalTree& operator=(const IntervalTree&) = delete;
  ~IntervalTree() { destroy(root_); }

  bool insert(long long low, long long high) {         // false when low > high
    if (low > high) return false;
    root_ = insertRec(root_, low, high);
    ++size_;
    return true;
  }
  bool erase(long long low, long long high) {          // removes one copy
    if (!find(root_, low, high)) return false;
    root_ = eraseRec(root_, low, high);
    --size_;
    return true;
  }
  std::vector<Interval> query(long long point) const { // all [l,h] with l<=point<=h
    std::vector<Interval> out;
    queryRec(root_, point, out);
    std::sort(out.begin(), out.end());
    return out;
  }
  int size() const { return size_; }
  bool empty() const { return size_ == 0; }

 private:
  struct Node {
    long long low, high, maxHigh;
    std::uint32_t pri;
    Node *left, *right;
    Node(long long lo, long long hi, std::uint32_t p)
        : low(lo), high(hi), maxHigh(hi), pri(p), left(nullptr), right(nullptr) {}
  };

  static void pull(Node* n) {
    long long m = n->high;
    if (n->left && n->left->maxHigh > m) m = n->left->maxHigh;
    if (n->right && n->right->maxHigh > m) m = n->right->maxHigh;
    n->maxHigh = m;
  }
  static Node* rotRight(Node* y) {
    Node* x = y->left; y->left = x->right; x->right = y;
    pull(y); pull(x); return x;
  }
  static Node* rotLeft(Node* x) {
    Node* y = x->right; x->right = y->left; y->left = x;
    pull(x); pull(y); return y;
  }
  static void destroy(Node* n) {
    if (!n) return;
    destroy(n->left); destroy(n->right); delete n;
  }
  static bool find(const Node* t, long long lo, long long hi) {
    while (t) {
      if (keyLess(lo, hi, t->low, t->high)) t = t->left;
      else if (keyLess(t->low, t->high, lo, hi)) t = t->right;
      else return true;
    }
    return false;
  }
  static std::uint32_t nextPri() {
    static thread_local std::mt19937 rng(0x9E3779B9u);
    return rng();
  }
  Node* insertRec(Node* t, long long lo, long long hi) {
    if (!t) return new Node(lo, hi, nextPri());
    if (keyLess(lo, hi, t->low, t->high)) {
      t->left = insertRec(t->left, lo, hi);
      if (t->left->pri > t->pri) t = rotRight(t);
    } else {
      t->right = insertRec(t->right, lo, hi);
      if (t->right->pri > t->pri) t = rotLeft(t);
    }
    pull(t);
    return t;
  }
  Node* eraseRec(Node* t, long long lo, long long hi) {
    if (!t) return nullptr;
    if (keyLess(lo, hi, t->low, t->high)) {
      t->left = eraseRec(t->left, lo, hi);
    } else if (keyLess(t->low, t->high, lo, hi)) {
      t->right = eraseRec(t->right, lo, hi);
    } else if (!t->left) { Node* r = t->right; delete t; return r; }
    else if (!t->right) { Node* l = t->left; delete t; return l; }
    else if (t->left->pri > t->right->pri) {   // rotate the node down, then recurse
      Node* p = t->left; t->left = p->right; p->right = t;
      p->right = eraseRec(p->right, lo, hi); pull(p); return p;
    } else {
      Node* p = t->right; t->right = p->left; p->left = t;
      p->left = eraseRec(p->left, lo, hi); pull(p); return p;
    }
    pull(t);
    return t;
  }
  static void queryRec(const Node* t, long long pt, std::vector<Interval>& out) {
    if (!t || t->maxHigh < pt) return;               // whole subtree ends before pt
    queryRec(t->left, pt, out);
    if (t->low <= pt && pt <= t->high) out.push_back(Interval{t->low, t->high});
    if (t->low <= pt) queryRec(t->right, pt, out);   // right subtree starts at t->low
  }

  Node* root_ = nullptr;
  int size_ = 0;
};

static std::vector<Interval> scan(const std::vector<Interval>& v, long long p) {
  std::vector<Interval> out;
  for (const Interval& iv : v)
    if (iv.low <= p && p <= iv.high) out.push_back(iv);
  std::sort(out.begin(), out.end());
  return out;
}

int main() {
  IntervalTree t;                                    // ---- empty tree ----
  assert(t.empty() && t.size() == 0);
  assert(t.query(0).empty() && t.query(-999).empty() && t.query(999).empty());
  assert(!t.erase(1, 5) && !t.erase(-3, -3));

  assert(t.insert(1, 5) && t.insert(3, 7));          // ---- overlaps ----
  assert(t.insert(6, 6) && t.insert(-10, -1));
  assert(!t.insert(9, 2));                           // empty interval rejected
  assert(t.size() == 4);
  auto r = t.query(4);
  assert(r.size() == 2 && r[0] == Interval{1, 5} && r[1] == Interval{3, 7});
  assert(t.query(5).size() == 2 && t.query(6).size() == 2);
  assert(t.query(-10).size() == 1 && t.query(-1).size() == 1);
  assert(t.query(0).empty() && t.query(8).empty());

  IntervalTree touch;                                // ---- touching endpoints ----
  touch.insert(1, 5); touch.insert(5, 10); touch.insert(10, 20);
  assert(touch.query(5).size() == 2 && touch.query(10).size() == 2);
  assert(touch.query(4).size() == 1 && touch.query(15).size() == 1);
  assert(touch.query(0).empty() && touch.query(21).empty());

  assert(t.erase(3, 7) && t.size() == 3);            // ---- erase ----
  assert(!t.erase(3, 7));
  assert(t.query(4).size() == 1 && t.query(6).size() == 1);
  assert(t.erase(-10, -1) && t.erase(6, 6) && t.erase(1, 5));
  assert(t.empty() && t.query(3).empty());

  IntervalTree dup;                                  // ---- duplicates ----
  for (int i = 0; i < 3; ++i) dup.insert(2, 4);
  assert(dup.query(3).size() == 3);
  assert(dup.erase(2, 4) && dup.size() == 2 && dup.query(3).size() == 2);
  assert(!dup.erase(2, 9));

  std::mt19937 rng(20240607u);                       // ---- randomized check ----
  IntervalTree rnd;
  std::vector<Interval> all;
  for (int i = 0; i < 500; ++i) {
    if (!all.empty() && rng() % 3 == 0) {
      auto k = rng() % all.size();
      if (rnd.erase(all[k].low, all[k].high))
        all.erase(all.begin() + static_cast<long>(k));
    } else {
      long long lo = static_cast<long long>(rng() % 20) - 5;
      long long hi = lo + static_cast<long long>(rng() % 8);
      rnd.insert(lo, hi);
      all.push_back(Interval{lo, hi});
    }
    assert(static_cast<int>(all.size()) == rnd.size());
  }
  for (int i = 0; i < 60; ++i) {
    long long p = static_cast<long long>(rng() % 30) - 8;
    assert(scan(all, p) == rnd.query(p));
  }
  std::cout << "all interval-tree tests passed\n";
  return 0;
}
