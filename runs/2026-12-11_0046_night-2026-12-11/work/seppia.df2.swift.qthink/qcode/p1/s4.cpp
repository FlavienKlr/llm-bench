// Interval tree: an ordinary BST keyed by the low endpoint, where every node
// caches the maximum high endpoint of its subtree (classic augmented structure).
//   insert / erase : O(height), worst case O(n)  (no rebalancing -> short code)
//   queryPoint(x)  : O(k + height), k = number of intervals reported
// Semantics: closed intervals [lo, hi]; a point x overlaps [lo, hi] iff
// lo <= x <= hi, so intervals merely touching x at an endpoint are reported.
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <limits>
#include <utility>
#include <vector>

class IntervalTree {
 public:
  using Interval = std::pair<int, int>;  // [lo, hi]

  bool insert(int lo, int hi) {  // returns false when lo > hi
    if (lo > hi) return false;
    root = insert(root, lo, hi);
    ++size_;
    return true;
  }

  bool erase(int lo, int hi) {  // removes one copy of [lo, hi] if present
    int before = size_;
    root = erase(root, lo, hi);
    return size_ != before;
  }

  template <class F>
  void queryPoint(int x, F f) const {  // f(lo, hi) for every overlapping interval
    walk(root, x, f);
  }

  std::vector<Interval> queryPoint(int x) const {
    std::vector<Interval> out;
    queryPoint(x, [&](int lo, int hi) { out.emplace_back(lo, hi); });
    return out;
  }

  int size() const { return size_; }
  bool empty() const { return size_ == 0; }
  void clear() { root = destroy(root); size_ = 0; }
  ~IntervalTree() { clear(); }

 private:
  struct Node {
    int lo, hi, maxHi;
    Node *left, *right;
    explicit Node(int l, int h) : lo(l), hi(h), maxHi(h), left(nullptr), right(nullptr) {}
  };
  Node *root = nullptr;
  int size_ = 0;

  static int maxHi(const Node *n) { return n ? n->maxHi : std::numeric_limits<int>::min(); }
  static void fix(Node *n) { n->maxHi = std::max({n->hi, maxHi(n->left), maxHi(n->right)}); }

  Node *insert(Node *t, int lo, int hi) {
    if (!t) return new Node(lo, hi);
    if (lo < t->lo) t->left = insert(t->left, lo, hi);
    else t->right = insert(t->right, lo, hi);  // equal keys pile to the right
    fix(t);
    return t;
  }

  Node *erase(Node *t, int lo, int hi) {
    if (!t) return nullptr;
    if (lo < t->lo) t->left = erase(t->left, lo, hi);
    else if (lo > t->lo) t->right = erase(t->right, lo, hi);
    else if (hi < t->hi) t->right = erase(t->right, lo, hi);
    else if (hi > t->hi) t->left = erase(t->left, lo, hi);
    else if (!t->left) { Node *r = t->right; delete t; --size_; return r; }
    else if (!t->right) { Node *l = t->left; delete t; --size_; return l; }
    else {  // two children: overwrite with the in-order successor, then delete it
      Node *s = t->right;
      while (s->left) s = s->left;
      t->lo = s->lo;
      t->hi = s->hi;
      t->right = erase(t->right, s->lo, s->hi);
    }
    fix(t);
    return t;
  }

  template <class F>
  void walk(const Node *t, int x, F f) const {
    if (!t) return;
    if (t->lo > x) { walk(t->left, x, f); return; }  // right subtree is entirely > x
    if (t->hi >= x) f(t->lo, t->hi);
    walk(t->left, x, f);
    if (maxHi(t->right) >= x) walk(t->right, x, f);  // prune with cached maxima
  }

  Node *destroy(Node *t) {
    if (t) { destroy(t->left); destroy(t->right); delete t; }
    return nullptr;
  }
};

using IV = IntervalTree::Interval;

static std::vector<IV> srt(std::vector<IV> v) { std::sort(v.begin(), v.end()); return v; }
static bool same(std::vector<IV> a, std::vector<IV> b) { return srt(std::move(a)) == srt(std::move(b)); }

int main() {
  // --- empty tree ---
  IntervalTree t;
  assert(t.empty() && t.size() == 0);
  assert(t.queryPoint(0).empty());
  assert(!t.erase(3, 4) && t.empty());
  assert(!t.insert(4, 3) && t.empty());  // inverted interval rejected

  t.insert(5, 9); t.insert(1, 3); t.insert(6, 6); t.insert(2, 7); t.insert(2, 7);
  assert(t.size() == 5 && !t.empty());

  // --- overlaps ---
  assert(same(t.queryPoint(6), {{5, 9}, {6, 6}, {2, 7}, {2, 7}}));
  assert(same(t.queryPoint(7), {{5, 9}, {2, 7}, {2, 7}}));
  assert(same(t.queryPoint(1), {{1, 3}, {2, 7}, {2, 7}}));
  assert(t.queryPoint(4) == std::vector<IV>{{2, 7}, {2, 7}});
  assert(t.queryPoint(0).empty() && t.queryPoint(10).empty());

  int hits = 0;  // callback flavour agrees and only reports true overlaps
  t.queryPoint(3, [&](int lo, int hi) { assert(lo <= 3 && 3 <= hi); ++hits; });
  assert(hits == 2);

  // --- touching endpoints count as overlap ---
  IntervalTree e;
  e.insert(2, 5);
  assert(e.queryPoint(2) == std::vector<IV>{{2, 5}});
  assert(e.queryPoint(5) == std::vector<IV>{{2, 5}});
  assert(e.queryPoint(1).empty() && e.queryPoint(6).empty());
  e.insert(5, 5);
  assert(same(e.queryPoint(5), {{2, 5}, {5, 5}}));
  e.clear();
  assert(e.empty() && e.queryPoint(2).empty());

  // --- erase: leaf, absent key, duplicate, node whose key moves to the root ---
  assert(t.erase(6, 6) && t.size() == 4);
  assert(!t.erase(4, 4) && t.size() == 4);
  assert(t.erase(2, 7) && t.size() == 3);
  assert(same(t.queryPoint(6), {{5, 9}, {2, 7}}));
  t.erase(5, 9);
  assert(t.size() == 2);
  assert(same(t.queryPoint(6), {{2, 7}}));
  assert(same(t.queryPoint(3), {{1, 3}, {2, 7}}));
  assert(t.queryPoint(8).empty() && t.queryPoint(0).empty());

  // --- brute-force cross check ---
  IntervalTree big;
  std::vector<IV> all;
  std::uint32_t rng = 1u;
  auto rnd = [&] { rng = rng * 1664525u + 1013904223u; return static_cast<int>((rng >> 8) % 40u); };
  for (int i = 0; i < 200; ++i) {
    int lo = rnd(), hi = lo + rnd();
    assert(big.insert(lo, hi));
    all.push_back({lo, hi});
  }
  assert(static_cast<int>(all.size()) == big.size());
  for (int x = -2; x < 85; ++x) {
    std::vector<IV> brute;
    for (const IV &iv : all)
      if (iv.first <= x && x <= iv.second) brute.push_back(iv);
    assert(same(big.queryPoint(x), brute));
  }
  while (!big.empty()) {  // erase the exact multiset that was inserted
    IV iv = all.back();
    all.pop_back();
    assert(big.erase(iv.first, iv.second));
  }
  assert(big.empty() && big.queryPoint(20).empty());
  return 0;
}
