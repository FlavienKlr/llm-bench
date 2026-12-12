#include <algorithm>
#include <cassert>
#include <iostream>
#include <optional>
#include <vector>

struct Interval {
  int lo, hi;
};

// IntervalTree stores intervals and indexes by their lo endpoint.
// Each node holds a sorted vector of intervals whose lo lies in [center, right).
// Intervals whose lo < center but hi >= center are stored in the node's own list.
// Searching for a point p walks down the BST: if p < center we check the node's
// own list; otherwise we also descend into the right child, pruning subtrees
// whose min/max lo can't contain overlapping intervals.
struct IntervalTree {
  struct Node {
    int center;
    int lo, hi;  // min/max lo in subtree (for pruning)
    std::vector<Interval> ivs;  // intervals with lo < center but hi >= center
    std::optional<Node> left, right;
  };
  std::optional<Node> root;

  // Collect all lo values (including from stored intervals) to pick good centers.
  void collectLows(const std::vector<Interval>& ivs, std::vector<int>& out) {
    for (auto& iv : ivs) out.push_back(iv.lo);
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
  }

  void build(std::vector<Interval> ivs, std::optional<Node>& node,
             std::vector<int>& sortedLows) {
    if (ivs.empty()) { node.reset(); return; }
    node.emplace();
    auto& nd = *node;

    // Pick center as the median lo value.
    int mid = sortedLows.size() / 2;
    nd.center = sortedLows[mid];

    // Partition intervals around center.
    std::vector<Interval> leftIvs, rightIvs;
    nd.lo = nd.hi = nd.ivs.empty() ? 0 : nd.ivs[0].lo;
    for (auto& iv : ivs) {
      if (iv.hi < nd.center) {
        leftIvs.push_back(iv);
      } else if (iv.lo <= nd.center) {
        // Spans center — store here.
        nd.ivs.push_back(iv);
      } else {
        rightIvs.push_back(iv);
      }
    }

    if (nd.ivs.empty()) {
      // Set a dummy; we'll fix min/max below.
      nd.lo = nd.hi = 0;
    }

    // Build children.
    std::vector<int> leftLows, rightLows;
    collectLows(leftIvs, leftLows);
    collectLows(rightIvs, rightLows);
    build(leftIvs, nd.left, leftLows);
    build(rightIvs, nd.right, rightLows);

    // Recompute lo/hi: min/max lo in this subtree.
    int lo = 1 << 30, hi = -(1 << 30);
    auto update = [&](int v) { lo = std::min(lo, v); hi = std::max(hi, v); };
    for (auto& iv : nd.ivs) update(iv.lo);
    if (nd.left)  { lo = std::min(lo, nd.left->lo);  hi = std::max(hi, nd.left->hi); }
    if (nd.right) { lo = std::min(lo, nd.right->lo);  hi = std::max(hi, nd.right->hi); }
    nd.lo = (lo == (1 << 30)) ? nd.center : lo;
    nd.hi = (hi == -(1 << 30)) ? nd.center : hi;
  }

  void buildTree(std::vector<Interval> ivs) {
    std::sort(ivs.begin(), ivs.end(), [](auto& a, auto& b) { return a.lo < b.lo; });
    std::vector<int> lows;
    collectLows(ivs, lows);
    build(ivs, root, lows);
  }

  void query(int point, std::vector<Interval>& out) const {
    if (!root) return;
    queryNode(*root, point, out);
  }

  void queryNode(const Node& nd, int point, std::vector<Interval>& out) const {
    // Intervals stored here have lo <= center and hi >= center.
    // They overlap point if lo <= point && hi >= point.
    for (auto& iv : nd.ivs) {
      if (iv.lo <= point && iv.hi >= point) out.push_back(iv);
    }
    // Left child: only intervals with lo < center. They overlap point if point < center.
    if (nd.left && point < nd.center && point >= nd.left->lo) {
      queryNode(*nd.left, point, out);
    }
    // Right child: intervals with lo > center (well, >= center, but those go to nd.ivs).
    // They overlap point if lo <= point, which requires point >= some lo in right subtree.
    if (nd.right && nd.right->lo <= point) {
      queryNode(*nd.right, point, out);
    }
  }

  void collectAll(const Node& nd, std::vector<Interval>& out) const {
    for (auto& iv : nd.ivs) out.push_back(iv);
    if (nd.left)  collectAll(*nd.left, out);
    if (nd.right) collectAll(*nd.right, out);
  }

  void collectAll(std::vector<Interval>& out) const {
    if (root) collectAll(*root, out);
  }
};

int main() {
  // --- Empty tree ---
  {
    IntervalTree t;
    std::vector<Interval> res;
    t.query(5, res);
    assert(res.empty());
  }

  // --- Basic overlaps ---
  {
    IntervalTree t;
    std::vector<Interval> ivs = {{1, 5}, {3, 7}, {10, 15}};
    t.buildTree(ivs);

    std::vector<Interval> res;
    t.query(4, res);
    // [1,5] and [3,7] overlap 4
    assert(res.size() == 2);

    res.clear();
    t.query(12, res);
    // [10,15] overlaps 12
    assert(res.size() == 1 && res[0].lo == 10 && res[0].hi == 15);

    res.clear();
    t.query(0, res);
    assert(res.empty());

    res.clear();
    t.query(100, res);
    assert(res.empty());
  }

  // --- Touching endpoints (inclusive) ---
  {
    IntervalTree t;
    std::vector<Interval> ivs = {{1, 3}, {3, 6}, {6, 9}};
    t.buildTree(ivs);

    std::vector<Interval> res;
    t.query(3, res);
    // [1,3] and [3,6] both touch 3
    assert(res.size() == 2);

    res.clear();
    t.query(6, res);
    // [3,6] and [6,9] both touch 6
    assert(res.size() == 2);

    res.clear();
    t.query(1, res);
    // [1,3] touches 1
    assert(res.size() == 1);

    res.clear();
    t.query(9, res);
    // [6,9] touches 9
    assert(res.size() == 1);
  }

  // --- Erase and re-insert via rebuild ---
  {
    IntervalTree t;
    std::vector<Interval> ivs = {{1, 10}, {5, 15}, {20, 30}, {25, 35}};
    t.buildTree(ivs);

    std::vector<Interval> res;
    t.query(22, res);
    assert(res.size() == 1 && res[0].lo == 20);

    // Erase by rebuilding without {20,30}
    std::vector<Interval> ivs2 = {{1, 10}, {5, 15}, {25, 35}};
    IntervalTree t2;
    t2.buildTree(ivs2);

    res.clear();
    t2.query(22, res);
    assert(res.empty());

    res.clear();
    t2.query(26, res);
    assert(res.size() == 1 && res[0].lo == 25);

    res.clear();
    t2.query(7, res);
    // [1,10] and [5,15] overlap 7
    assert(res.size() == 2);
  }

  // --- Larger stress-ish test ---
  {
    IntervalTree t;
    std::vector<Interval> ivs;
    for (int i = 0; i < 50; ++i) {
      ivs.push_back({i, i + 5});
    }
    t.buildTree(ivs);

    std::vector<Interval> res;
    t.query(25, res);
    // All intervals [i, i+5] where i <= 25 <= i+5 => 20 <= i <= 25 => 6 intervals
    assert(res.size() == 6);

    res.clear();
    t.query(100, res);
    assert(res.empty());

    res.clear();
    t.query(0, res);
    // [0,5] overlaps 0
    assert(res.size() == 1);
  }

  std::cout << "All tests passed.\n";
  return 0;
}
