// Interval tree (augmented BST): insert, erase, query all intervals containing a point.
// Intervals are treated as closed [lo, hi].
#include <algorithm>
#include <cassert>
#include <climits>
#include <vector>

struct Interval {
  long long lo, hi;
};
inline bool operator<(const Interval& a, const Interval& b) {
  return a.lo < b.lo || (a.lo == b.lo && a.hi < b.hi);
}
inline bool operator==(const Interval& a, const Interval& b) { return !(a < b) && !(b < a); }

class IntervalTree {
  struct Node {
    Interval iv;
    long long maxHi;  // max hi over this node's subtree (incl. node)
    Node* l = nullptr;
    Node* r = nullptr;
    explicit Node(const Interval& i) : iv(i), maxHi(i.hi) {}
  };

  static long long maxHi(Node* n) { return n ? n->maxHi : LLONG_MIN; }
  static void pull(Node* n) {
    n->maxHi = std::max(n->iv.hi, std::max(maxHi(n->l), maxHi(n->r)));
  }

  Node* root_ = nullptr;
  std::size_t size_ = 0;

  Node* insertRec(Node* n, const Interval& iv) {
    if (!n) { ++size_; return new Node(iv); }
    if (iv < n->iv) n->l = insertRec(n->l, iv);
    else n->r = insertRec(n->r, iv);
    pull(n);
    return n;
  }

  // Returns true iff the exact interval was found and removed.
  bool eraseRec(Node*& n, const Interval& iv) {
    if (!n) return false;
    bool removed;
    if (iv < n->iv) removed = eraseRec(n->l, iv);
    else if (n->iv < iv) removed = eraseRec(n->r, iv);
    else {
      removed = true;
      if (!n->l) { Node* r = n->r; delete n; n = r; }
      else if (!n->r) { Node* l = n->l; delete n; n = l; }
      else {  // replace with in-order successor
        Node* s = n->r;
        while (s->l) s = s->l;
        n->iv = s->iv;
        eraseRec(n->r, s->iv);
      }
    }
    if (removed) { --size_; pull(n); }
    return removed;
  }

  void queryRec(const Node* n, long long x, std::vector<Interval>& out) const {
    if (!n || n->maxHi < x) return;
    queryRec(n->l, x, out);
    if (n->iv.lo <= x && x <= n->iv.hi) out.push_back(n->iv);
    if (n->iv.lo <= x) queryRec(n->r, x, out);
  }

  void destroy(Node* n) {
    if (!n) return;
    destroy(n->l);
    destroy(n->r);
    delete n;
  }

 public:
  IntervalTree() = default;
  IntervalTree(const IntervalTree&) = delete;
  IntervalTree& operator=(const IntervalTree&) = delete;
  ~IntervalTree() { destroy(root_); }

  void insert(const Interval& iv) { root_ = insertRec(root_, iv); }
  bool erase(const Interval& iv) { return eraseRec(root_, iv); }

  std::vector<Interval> query(long long x) const {
    std::vector<Interval> out;
    queryRec(root_, x, out);
    return out;
  }

  bool empty() const { return size_ == 0; }
  std::size_t size() const { return size_; }
};

static bool has(const std::vector<Interval>& v, const Interval& iv) {
  return std::find(v.begin(), v.end(), iv) != v.end();
}

int main() {
  IntervalTree t;

  // empty tree
  assert(t.empty());
  assert(t.query(0).empty());
  assert(t.query(-5).empty());
  assert(!t.erase({1, 2}));

  t.insert({1, 5});
  t.insert({2, 10});
  t.insert({6, 9});
  t.insert({12, 15});
  assert(t.size() == 4);
  assert(!t.empty());

  // interior point
  {
    auto v = t.query(3);
    assert(v.size() == 2 && has(v, {1, 5}) && has(v, {2, 10}));
  }
  // touching endpoints (closed intervals)
  assert(has(t.query(5), {1, 5}));
  assert(has(t.query(1), {1, 5}));
  assert(has(t.query(9), {6, 9}));
  assert(has(t.query(15), {12, 15}));
  // gap point
  assert(t.query(11).empty());
  assert(t.query(0).empty());
  assert(t.query(100).empty());

  // duplicate lows
  t.insert({4, 6});
  t.insert({4, 8});
  {
    auto v = t.query(5);
    assert(v.size() == 4 && has(v, {4, 6}) && has(v, {4, 8}));
  }

  // erase and re-query (exercises subtree max maintenance)
  assert(t.erase({2, 10}));
  assert(t.size() == 5);
  {
    auto v = t.query(3);
    assert(!has(v, {2, 10}) && has(v, {1, 5}) && has(v, {4, 6}) && has(v, {4, 8}));
  }
  assert(!t.erase({999, 1000}));  // not present
  assert(t.size() == 5);

  // erase everything
  for (Interval iv : {Interval{1,5}, {2,10}, {6,9}, {12,15}, {4,6}, {4,8}}) t.erase(iv);
  assert(t.empty());
  assert(t.query(5).empty());

  t.insert({5, 5});  // degenerate point interval
  assert(t.query(5).size() == 1);
  assert(t.query(4).empty());
  assert(t.query(6).empty());

  return 0;
}
