#include <algorithm>
#include <cassert>
#include <iostream>
#include <utility>
#include <vector>

using Interval = std::pair<int, int>;

// Augmented BST (by left endpoint) where each node caches the maximum
// right endpoint of its subtree, enabling pruning for point queries.
struct IntervalTree {
  struct Node {
    int l, r, maxR, cnt;
    Node *left, *right;
    explicit Node(int l_, int r_)
        : l(l_), r(r_), maxR(r_), cnt(1), left(nullptr), right(nullptr) {}
  };
  Node *root = nullptr;

  static int best(int a, const Node *n) { return n ? std::max(a, n->maxR) : a; }
  void pull(Node *t) {
    t->maxR = std::max({t->r, best(t->r, t->left), best(t->r, t->right)});
  }

  Node *insert(Node *t, int l, int r) {
    if (!t) return new Node(l, r);
    if (std::make_pair(l, r) < std::make_pair(t->l, t->r)) t->left = insert(t->left, l, r);
    else if (std::make_pair(t->l, t->r) < std::make_pair(l, r)) t->right = insert(t->right, l, r);
    else { ++t->cnt; return t; }  // duplicate interval: only counter changes
    pull(t);
    return t;
  }
  void insert(int l, int r) { root = insert(root, l, r); }

  Node *eraseRec(Node *t, int l, int r, bool &removed) {
    if (!t) return t;
    Interval key{t->l, t->r}, target{l, r};
    if (target < key)        t->left  = eraseRec(t->left,  l, r, removed);
    else if (key < target)   t->right = eraseRec(t->right, l, r, removed);
    else if (t->cnt > 1)   { --t->cnt; removed = true; }
    else {
      removed = true;
      if (!t->left)  { Node *c = t->right; delete t; return c; }
      if (!t->right) { Node *c = t->left;  delete t; return c; }
      Node *s = t->right;
      while (s->left) s = s->left;  // in-order successor: unique key
      t->l = s->l; t->r = s->r; t->cnt = 1;
      bool dummy = false;
      t->right = eraseRec(t->right, s->l, s->r, dummy);
    }
    pull(t);
    return t;
  }
  bool erase(int l, int r) {
    bool removed = false;
    root = eraseRec(root, l, r, removed);
    return removed;
  }

  // All stored intervals [l, r] with l <= x <= r (closed; touching counts).
  void collect(const Node *t, int x, std::vector<Interval> &out) const {
    if (!t || t->maxR < x) return;                 // whole subtree ends before x
    collect(t->left, x, out);
    if (t->l <= x && x <= t->r)
      for (int i = 0; i < t->cnt; ++i) out.emplace_back(t->l, t->r);
    if (t->l <= x) collect(t->right, x, out);      // right subtree starts >= t->l
  }
  std::vector<Interval> query(int x) const {       // results in ascending order
    std::vector<Interval> out;
    collect(root, x, out);
    return out;
  }

  void clear(Node *t) { if (t) { clear(t->left); clear(t->right); delete t; } }
  ~IntervalTree() { clear(root); }
};

int main() {
  IntervalTree t;
  // Empty tree
  assert(t.query(0).empty());
  assert(!t.erase(1, 5));
  assert(t.query(-7).empty());

  t.insert(1, 5); t.insert(5, 9); t.insert(10, 12); t.insert(2, 3); t.insert(1, 5);

  // Overlaps and touching endpoints (x=5 touches right end of [1,5] and left end of [5,9])
  assert(t.query(5)  == std::vector<Interval>{{1, 5}, {1, 5}, {5, 9}});
  assert(t.query(2)  == std::vector<Interval>{{1, 5}, {1, 5}, {2, 3}});
  assert(t.query(4)  == std::vector<Interval>{{1, 5}, {1, 5}});
  assert(t.query(9)  == std::vector<Interval>{{5, 9}});
  assert(t.query(12) == std::vector<Interval>{{10, 12}});
  assert(t.query(0).empty() && t.query(100).empty());

  // Erase: duplicates first, then interior keys
  assert(t.erase(1, 5));                                    // one copy remains
  assert(t.query(5) == std::vector<Interval>{{1, 5}, {5, 9}});
  assert(t.query(2) == std::vector<Interval>{{1, 5}});
  assert(t.erase(1, 5));                                    // last copy gone
  assert(!t.erase(1, 5));                                   // nothing to remove
  assert(t.query(2) == std::vector<Interval>{{2, 3}});
  assert(t.erase(5, 9) && t.erase(2, 3) && t.erase(10, 12));
  assert(t.query(5).empty() && t.query(11).empty());
  assert(!t.erase(5, 9));

  // Stress vs brute force with many overlapping (duplicate) intervals
  IntervalTree s;
  for (int i = 0; i < 40; ++i) s.insert(i * 3 % 17, i * 3 % 17 + 5);
  for (int x = -2; x <= 24; ++x) {
    std::vector<Interval> want;
    for (int i = 0; i < 40; ++i)
      if (i * 3 % 17 <= x && x <= i * 3 % 17 + 5) want.emplace_back(i * 3 % 17, i * 3 % 17 + 5);
    std::sort(want.begin(), want.end());
    assert(s.query(x) == want);
  }
  for (int i = 0; i < 40; i += 2) assert(s.erase(i * 3 % 17, i * 3 % 17 + 5));
  for (int x = -2; x <= 24; ++x) {
    std::vector<Interval> want;
    for (int i = 1; i < 40; i += 2)
      if (i * 3 % 17 <= x && x <= i * 3 % 17 + 5) want.emplace_back(i * 3 % 17, i * 3 % 17 + 5);
    std::sort(want.begin(), want.end());
    assert(s.query(x) == want);
  }
  for (int i = 1; i < 40; i += 2) assert(s.erase(i * 3 % 17, i * 3 % 17 + 5));
  assert(s.query(7).empty());
  assert(!s.erase(0, 5));

  std::cout << "All tests passed\n";
}
