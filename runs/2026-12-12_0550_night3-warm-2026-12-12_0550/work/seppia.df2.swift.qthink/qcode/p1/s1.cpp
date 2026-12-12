// Interval tree: a BST keyed on (lo, hi), augmented with the maximum endpoint
// stored in each subtree. Supports insert, erase and "all intervals covering p".
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <random>
#include <utility>
#include <vector>

class IntervalTree {
 public:
  using Interval = std::pair<long long, long long>;

  IntervalTree() = default;
  ~IntervalTree() { destroy(root_); }
  IntervalTree(const IntervalTree&) = delete;
  IntervalTree& operator=(const IntervalTree&) = delete;

  void insert(long long lo, long long hi) { insertAt(root_, lo, hi); }
  bool erase(long long lo, long long hi) { return eraseAt(root_, lo, hi); }

  // Every stored interval [a,b] with a <= p <= b, sorted, duplicates included.
  std::vector<Interval> query(long long p) const {
    std::vector<Interval> out;
    collect(root_, p, out);
    std::sort(out.begin(), out.end());
    return out;
  }

  std::size_t size() const { return n_; }
  bool empty() const { return n_ == 0; }
  void clear() { destroy(root_); root_ = nullptr; n_ = 0; }

 private:
  struct Node {
    long long lo, hi, maxHi;
    int dup;
    Node* l;
    Node* r;
    explicit Node(long long a, long long b)
        : lo(a), hi(b), maxHi(b), dup(1), l(nullptr), r(nullptr) {}
  };

  Node* root_ = nullptr;
  std::size_t n_ = 0;

  static void pull(Node* x) {
    x->maxHi = x->hi;
    if (x->l) x->maxHi = std::max(x->maxHi, x->l->maxHi);
    if (x->r) x->maxHi = std::max(x->maxHi, x->r->maxHi);
  }

  void insertAt(Node*& t, long long lo, long long hi) {
    if (!t) { t = new Node(lo, hi); ++n_; return; }
    if (lo < t->lo) insertAt(t->l, lo, hi);
    else if (lo > t->lo || hi < t->hi) insertAt(t->r, lo, hi);
    else { ++t->dup; ++n_; return; }  // duplicate key: no structural change
    pull(t);
  }

  static Node* extractMin(Node*& t) {  // unlink and return leftmost node
    if (!t->l) { Node* m = t; t = t->r; return m; }
    Node* m = extractMin(t->l);
    pull(t);
    return m;
  }

  bool eraseAt(Node*& t, long long lo, long long hi) {
    if (!t) return false;
    if (lo < t->lo) { bool d = eraseAt(t->l, lo, hi); if (d) pull(t); return d; }
    if (lo > t->lo || hi < t->hi) { bool d = eraseAt(t->r, lo, hi); if (d) pull(t); return d; }
    if (t->dup > 1) { --t->dup; --n_; return true; }
    if (!t->l) { Node* d = t; t = t->r; delete d; --n_; return true; }
    if (!t->r) { Node* d = t; t = t->l; delete d; --n_; return true; }
    Node* s = extractMin(t->r);  // in-order successor: smallest key > (lo,hi)
    t->lo = s->lo; t->hi = s->hi; t->dup = s->dup;
    delete s;
    --n_;
    pull(t);
    return true;
  }

  static void collect(const Node* t, long long p, std::vector<Interval>& out) {
    if (!t || t->maxHi < p) return;  // no interval in this subtree reaches p
    if (t->l && t->l->maxHi >= p) collect(t->l, p, out);
    if (t->lo <= p) {
      for (int i = 0; i < t->dup; ++i) out.emplace_back(t->lo, t->hi);
      collect(t->r, p, out);  // right subtree only if its keys can cover p
    }
  }

  static void destroy(Node* t) {
    if (!t) return;
    destroy(t->l);
    destroy(t->r);
    delete t;
  }
};

static bool has(const std::vector<IntervalTree::Interval>& v, long long lo, long long hi) {
  return std::find(v.begin(), v.end(), IntervalTree::Interval{lo, hi}) != v.end();
}

int main() {
  IntervalTree t;
  assert(t.empty() && t.size() == 0);
  assert(t.query(0).empty() && t.query(-7).empty() && t.query(1000).empty());
  assert(!t.erase(1, 5));
  t.clear();

  t.insert(1, 5); t.insert(2, 3); t.insert(6, 9);
  assert(t.size() == 3);
  assert(t.query(3) == std::vector<IntervalTree::Interval>{{1, 5}, {2, 3}});
  assert(t.query(2) == std::vector<IntervalTree::Interval>{{1, 5}, {2, 3}});
  assert(t.query(6) == std::vector<IntervalTree::Interval>{{6, 9}});
  assert(t.query(0).empty() && t.query(10).empty() && t.query(4).size() == 1);

  // Touching endpoints (closed intervals): p == hi and p == lo both count.
  t.insert(4, 4);
  auto q = t.query(5);
  assert(has(q, 1, 5) && !has(q, 6, 9));
  assert(has(t.query(4), 4, 4) && !has(t.query(4), 1, 5));
  assert(has(t.query(1), 1, 5) && has(t.query(9), 6, 9));

  // Duplicates and their removal.
  t.insert(4, 4);
  assert(t.query(4).size() == 2 && t.size() == 5);
  assert(t.erase(4, 4) && t.query(4).size() == 1 && t.size() == 4);
  assert(t.erase(4, 4) && t.query(4).size() == 0 && t.size() == 3);
  assert(!t.erase(4, 4));

  // Erasing leaves (root, interior) keeps queries consistent.
  assert(t.erase(2, 3) && !has(t.query(3), 2, 3));
  assert(t.erase(1, 5) && !has(t.query(1), 1, 5) && !has(t.query(3), 1, 5));
  assert(t.size() == 1 && t.query(9) == std::vector<IntervalTree::Interval>{{6, 9}});
  assert(t.erase(6, 9) && t.empty());

  // Randomized cross-check against a brute-force list.
  std::mt19937 rng(20240607);
  std::vector<IntervalTree::Interval> ref;
  IntervalTree rnd;
  for (int i = 0; i < 400; ++i) {
    long long lo = static_cast<long long>(rng() % 30);
    long long hi = lo + static_cast<long long>(rng() % 6);
    rnd.insert(lo, hi);
    ref.push_back({lo, hi});
  }
  assert(rnd.size() == ref.size());
  for (int i = 0; i < 300; ++i) {
    long long p = static_cast<long long>(rng() % 40) - 5;
    std::vector<IntervalTree::Interval> want;
    for (const auto& iv : ref)
      if (iv.first <= p && p <= iv.second) want.push_back(iv);
    std::sort(want.begin(), want.end());
    assert(rnd.query(p) == want);
  }
  while (!ref.empty()) {
    std::size_t k = rng() % ref.size();
    assert(rnd.erase(ref[k].first, ref[k].second));
    ref.erase(ref.begin() + static_cast<long long>(k));
  }
  assert(rnd.empty() && rnd.size() == 0);
  for (long long p = -5; p <= 40; ++p) assert(rnd.query(p).empty());

  return 0;
}
