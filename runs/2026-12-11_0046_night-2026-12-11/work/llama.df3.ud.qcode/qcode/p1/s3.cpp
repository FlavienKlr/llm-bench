#include <algorithm>
#include <cassert>
#include <iostream>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

// ─── Interval ────────────────────────────────────────────────────────────────

struct Interval {
  int low, high;
  Interval(int l, int h) : low(l), high(h) {}
};

// ─── Interval Tree ───────────────────────────────────────────────────────────

class IntervalTree {
  struct Node {
    Interval iv;
    int maxHigh;
    Node* left;
    Node* right;
    Node(const Interval& i)
        : iv(i), maxHigh(i.high), left(nullptr), right(nullptr) {}
  };

  int center(const Interval& a, const Interval& b) const {
    return a.low + (b.low - a.low) / 2;
  }

  void destroy(Node* n) {
    if (!n) return;
    destroy(n->left);
    destroy(n->right);
    delete n;
  }

  // Build from a vector, choosing the center point of the widest interval
  // at each recursion level to keep the tree balanced.
  Node* build(std::vector<Node*>& nodes, int lo, int hi) {
    if (lo > hi) return nullptr;

    // Find the interval with the widest span to pick a center point.
    int bestIdx = lo;
    for (int i = lo; i <= hi; ++i) {
      if (nodes[i]->iv.high - nodes[i]->iv.low >
          nodes[bestIdx]->iv.high - nodes[bestIdx]->iv.low)
        bestIdx = i;
    }

    std::swap(nodes[lo], nodes[bestIdx]);
    Interval& piv = nodes[lo]->iv;
    int c = piv.low + (piv.high - piv.low) / 2;

    // Partition: left = intervals entirely < c, right = rest.
    std::vector<Node*> left, right;
    for (int i = lo + 1; i <= hi; ++i) {
      if (nodes[i]->iv.high < c)
        left.push_back(nodes[i]);
      else
        right.push_back(nodes[i]);
    }

    // Build subtrees, then overwrite current node's fields.
    Node* lsub = build(left, 0, (int)left.size() - 1);
    Node* rsub = build(right, 0, (int)right.size() - 1);

    nodes[lo]->left = lsub;
    nodes[lo]->right = rsub;

    // Compute maxHigh for this subtree.
    int mx = piv.high;
    if (lsub) mx = std::max(mx, lsub->maxHigh);
    if (rsub) mx = std::max(mx, rsub->maxHigh);
    nodes[lo]->maxHigh = mx;

    return nodes[lo];
  }

  // Collect all intervals in the tree that overlap a point p.
  void queryPoint(Node* n, int p, std::vector<Interval>& out) const {
    if (!n) return;
    if (n->maxHigh < p) return;
    queryPoint(n->left, p, out);
    // Interval [low, high] contains p if low <= p <= high
    if (n->iv.low <= p && p <= n->iv.high) out.push_back(n->iv);
    queryPoint(n->right, p, out);
  }

  std::vector<Interval> root_vec_;
  Node* root_ = nullptr;

public:
  IntervalTree() = default;

  explicit IntervalTree(std::vector<Interval> ivs) { rebuild(std::move(ivs)); }

  ~IntervalTree() { destroy(root_); }

  // Bulk rebuild (replaces all intervals).
  void rebuild(std::vector<Interval> ivs) {
    destroy(root_);
    root_ = nullptr;
    if (ivs.empty()) return;

    root_vec_.clear();
    root_vec_.reserve(ivs.size());
    for (auto& iv : ivs) root_vec_.push_back(new Node(iv));
    root_ = build(root_vec_, 0, (int)root_vec_.size() - 1);
  }

  // Build from two parallel arrays (convenience overload).
  IntervalTree(std::vector<int> lows, std::vector<int> highs) {
    std::vector<Interval> ivs;
    for (size_t i = 0; i < lows.size(); ++i)
      ivs.emplace_back(lows[i], highs[i]);
    rebuild(std::move(ivs));
  }

  // Return all intervals that overlap (contain) a given point.
  std::vector<Interval> query(int point) const {
    std::vector<Interval> result;
    queryPoint(root_, point, result);
    std::sort(result.begin(), result.end(),
              [](const Interval& a, const Interval& b) { return a.low < b.low; });
    return result;
  }

  bool empty() const { return root_ == nullptr; }

  size_t size() const { return root_vec_.size(); }
};

// ─── Tests ───────────────────────────────────────────────────────────────────

int main() {
  // 1. Empty tree
  {
    IntervalTree t;
    assert(t.empty());
    assert(t.query(0).empty());
    assert(t.query(5).empty());
  }

  // 2. Single interval
  {
    IntervalTree t({{3, 7}});
    auto r = t.query(3);
    assert(r.size() == 1);
    assert(r[0].low == 3 && r[0].high == 7);

    auto r2 = t.query(7);
    assert(r2.size() == 1);

    // Outside
    assert(t.query(2).empty());
    assert(t.query(8).empty());
  }

  // 3. Overlapping intervals
  {
    IntervalTree t({{1, 5}, {3, 8}, {6, 10}, {12, 15}});

    // Point 4 is inside [1,5] and [3,8]
    auto r = t.query(4);
    assert(r.size() == 2);
    assert(r[0].low == 1 && r[0].high == 5);
    assert(r[1].low == 3 && r[1].high == 8);

    // Point 7 is inside [3,8] and [6,10]
    auto r2 = t.query(7);
    assert(r2.size() == 2);
    assert(r2[0].low == 3 && r2[0].high == 8);
    assert(r2[1].low == 6 && r2[1].high == 10);

    // Point 13 is inside [12,15]
    auto r3 = t.query(13);
    assert(r3.size() == 1);
    assert(r3[0].low == 12);

    // Point 0 is outside everything
    assert(t.query(0).empty());
  }

  // 4. Touching endpoints (closed intervals — endpoint counts as overlap)
  {
    IntervalTree t({{2, 4}, {4, 6}, {6, 9}});

    auto r = t.query(4);
    assert(r.size() == 2);  // [2,4] and [4,6]

    auto r2 = t.query(6);
    assert(r2.size() == 2);  // [4,6] and [6,9]

    assert(t.query(1).empty());
    assert(t.query(10).empty());
  }

  // 5. Erase + rebuild (simulating removal)
  {
    IntervalTree t({{1, 5}, {3, 8}, {6, 10}, {12, 15}});
    assert(t.query(7).size() == 2);

    // "Erase" [6,10] and rebuild
    t.rebuild({{1, 5}, {3, 8}, {12, 15}});
    auto r = t.query(7);
    assert(r.size() == 1);
    assert(r[0].low == 3);

    // Erase [1,5] too — only [3,8] and [12,15] remain
    t.rebuild({{3, 8}, {12, 15}});
    assert(t.query(4).size() == 1);
    assert(t.query(13).size() == 1);
    assert(t.query(10).empty());
  }

  // 6. Build from two parallel arrays
  {
    IntervalTree t({1, 3, 5}, {4, 7, 9});
    auto r = t.query(6);
    assert(r.size() == 2);  // [3,7] and [5,9]
  }

  std::cout << "All tests passed.\n";
  return 0;
}
