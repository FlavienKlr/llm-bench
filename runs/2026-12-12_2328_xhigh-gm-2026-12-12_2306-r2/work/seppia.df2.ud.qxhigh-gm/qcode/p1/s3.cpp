// Interval tree: an AVL tree keyed by (lo, hi) and augmented with the
// [minLo, maxHi] envelope of every subtree, so point queries can prune
// whole branches.  Endpoints are inclusive: [lo, hi] covers p <=> lo<=p<=hi.
#include <algorithm>
#include <cassert>
#include <climits>
#include <iostream>
#include <vector>

namespace {

struct Interval { int lo, hi; };
bool operator<(Interval a, Interval b) {
  return a.lo != b.lo ? a.lo < b.lo : a.hi < b.hi;
}
bool operator==(Interval a, Interval b) { return !(a < b) && !(b < a); }
bool covers(const Interval& iv, int p) { return iv.lo <= p && p <= iv.hi; }
Interval mk(int lo, int hi) { return Interval{lo, hi}; }
using V = std::vector<Interval>;

struct Node {
  Interval iv;
  int minLo, maxHi, height;
  Node *left, *right;
  explicit Node(Interval i)
      : iv(i), minLo(i.lo), maxHi(i.hi), height(1), left(nullptr), right(nullptr) {}
};
int ht(const Node* n) { return n ? n->height : 0; }
int minLo(const Node* n) { return n ? n->minLo : INT_MAX; }
int maxHi(const Node* n) { return n ? n->maxHi : INT_MIN; }
void pull(Node* n) {  // refresh the height and envelope of n
  n->height = 1 + std::max(ht(n->left), ht(n->right));
  n->minLo = std::min(n->iv.lo, std::min(minLo(n->left), minLo(n->right)));
  n->maxHi = std::max(n->iv.hi, std::max(maxHi(n->left), maxHi(n->right)));
}
Node* rotRight(Node* y) {
  Node* x = y->left; y->left = x->right; x->right = y; pull(y); pull(x); return x;
}
Node* rotLeft(Node* x) {
  Node* y = x->right; x->right = y->left; y->left = x; pull(x); pull(y); return y;
}
Node* rebalance(Node* t) {
  int bf = ht(t->left) - ht(t->right);
  if (bf > 1) {
    if (ht(t->left->left) < ht(t->left->right)) t->left = rotLeft(t->left);
    return rotRight(t);
  }
  if (bf < -1) {
    if (ht(t->right->right) < ht(t->right->left)) t->right = rotRight(t->right);
    return rotLeft(t);
  }
  return t;
}
Node* insertNode(Node* t, Interval iv, bool& ok) {
  if (!t) { ok = true; return new Node(iv); }
  if (iv < t->iv)      t->left  = insertNode(t->left, iv, ok);
  else if (t->iv < iv) t->right = insertNode(t->right, iv, ok);
  else { ok = false; return t; }  // exact duplicates are not stored twice
  pull(t);
  return rebalance(t);
}
Node* minValueNode(Node* n) { while (n->left) n = n->left; return n; }
Node* eraseNode(Node* t, Interval iv, bool& found) {
  if (!t) return nullptr;
  if (iv < t->iv)      t->left  = eraseNode(t->left, iv, found);
  else if (t->iv < iv) t->right = eraseNode(t->right, iv, found);
  else {
    found = true;
    if (!t->left || !t->right) {
      Node* child = t->left ? t->left : t->right;
      delete t; t = child;
      if (!t) return nullptr;
    } else {
      Node* s = minValueNode(t->right);
      t->iv = s->iv;
      t->right = eraseNode(t->right, s->iv, found);
    }
  }
  pull(t);
  return rebalance(t);
}
void freeTree(Node* n) {
  if (n) { freeTree(n->left); freeTree(n->right); delete n; }
}
void collect(const Node* t, int p, V& out) {
  if (!t || t->maxHi < p || t->minLo > p) return;  // subtree misses p entirely
  collect(t->left, p, out);
  if (covers(t->iv, p)) out.push_back(t->iv);
  collect(t->right, p, out);
}

class IntervalTree {
 public:
  IntervalTree() = default;
  ~IntervalTree() { freeTree(root_); }
  IntervalTree(const IntervalTree&) = delete;
  IntervalTree& operator=(const IntervalTree&) = delete;
  bool insert(Interval iv) {
    bool ok = false;
    root_ = insertNode(root_, iv, ok);
    if (ok) ++n_;
    return ok;
  }
  bool erase(Interval iv) {
    bool found = false;
    root_ = eraseNode(root_, iv, found);
    if (found) --n_;
    return found;
  }
  V query(int p) const {  // every stored interval covering p, sorted
    V out;
    collect(root_, p, out);
    std::sort(out.begin(), out.end());
    return out;
  }
  bool empty() const { return n_ == 0; }
  int size() const { return n_; }
  void clear() { freeTree(root_); root_ = nullptr; n_ = 0; }

 private:
  Node* root_ = nullptr;
  int n_ = 0;
};

}  // namespace

int main() {
  IntervalTree t;  // ---------- empty tree ----------
  assert(t.empty() && t.size() == 0);
  assert(t.query(0).empty() && t.query(-1000).empty() && t.query(1000).empty());
  assert(!t.erase(mk(3, 7)) && t.empty());
  t.clear();  // clearing an empty tree is harmless

  // ---------- insert, overlaps, touching endpoints ----------
  for (Interval iv : {mk(1, 4), mk(5, 9), mk(9, 12), mk(5, 5), mk(20, 30)})
    assert(t.insert(iv));
  assert(!t.insert(mk(5, 9)));  // duplicates rejected
  assert(t.size() == 5 && !t.empty());
  assert(t.query(0).empty());                    // before everything
  assert(t.query(1) == V{mk(1, 4)});             // lower endpoint
  assert(t.query(4) == V{mk(1, 4)});             // upper endpoint
  assert(t.query(5) == (V{mk(5, 5), mk(5, 9)}));
  assert(t.query(9) == (V{mk(5, 9), mk(9, 12)}));  // touches both
  assert(t.query(13).empty());                   // gap
  assert(t.query(25) == V{mk(20, 30)});
  assert(t.query(100).empty());                  // after everything

  // ---------- erase ----------
  assert(!t.erase(mk(7, 8)) && t.size() == 5);
  assert(t.erase(mk(5, 9)) && t.size() == 4);
  assert(t.query(5) == V{mk(5, 5)});
  assert(t.query(9) == V{mk(9, 12)});
  assert(t.erase(mk(9, 12)) && t.query(9).empty() && t.size() == 3);
  assert(t.erase(mk(20, 30)) && t.erase(mk(1, 4)) && t.erase(mk(5, 5)));
  assert(t.empty() && t.size() == 0);
  for (int p = -5; p <= 40; ++p) assert(t.query(p).empty());
  assert(t.insert(mk(0, 0)) && t.query(0) == V{mk(0, 0)});  // reusable

  // ---------- randomised cross-check against brute force ----------
  IntervalTree big;
  std::vector<Interval> all;
  unsigned s = 12345u;
  auto rnd = [&s] { s = s * 1664525u + 1013904223u; return int((s >> 8) % 40); };
  auto check = [&](const V& ref) {
    for (int i = 0; i < 100; ++i) {
      int p = rnd();
      V want;
      for (const Interval& e : ref) if (covers(e, p)) want.push_back(e);
      std::sort(want.begin(), want.end());
      assert(big.query(p) == want);
    }
  };
  while (int(all.size()) < 200) {
    int x = rnd(), y = rnd();
    if (x > y) std::swap(x, y);
    if (big.insert(mk(x, y))) all.push_back(mk(x, y));
  }
  assert(big.size() == 200);
  check(all);
  V rest;
  for (int i = 0; i < (int)all.size(); ++i) {
    if (i % 2) rest.push_back(all[i]); else assert(big.erase(all[i]));
  }
  assert(big.size() == 100 && (int)rest.size() == 100);
  assert(!big.erase(mk(-5, -1)));
  check(rest);
  std::cout << "all tests passed\n";
}
