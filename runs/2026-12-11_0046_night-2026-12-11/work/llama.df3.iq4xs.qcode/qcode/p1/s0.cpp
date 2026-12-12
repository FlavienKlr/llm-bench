#include <algorithm>
#include <cassert>
#include <iostream>
#include <optional>
#include <set>
#include <vector>

class IntervalTree {
  struct Node {
    int lo, hi, max_hi;
    Node(int l, int h) : lo(l), hi(h), max_hi(h) {}
  };

  std::vector<Node> nodes;

  // Insert node data at end, return index
  int addNode(int lo, int hi) {
    nodes.emplace_back(lo, hi);
    int idx = (int)nodes.size() - 1;
    // Update max_hi up the implicit tree (array-based heap structure)
    while (idx > 0) {
      int parent = (idx - 1) / 2;
      nodes[parent].max_hi = std::max(nodes[parent].max_hi, nodes[idx].max_hi);
      idx = parent;
    }
    return idx;
  }

  // Collect all intervals whose [lo,hi] overlaps with point p
  void queryPoint(int idx, int p, std::vector<std::pair<int, int>>& out) const {
    if (idx >= (int)nodes.size()) return;
    if (nodes[idx].max_hi < p) return; // no interval in this subtree reaches p
    const auto& nd = nodes[idx];
    if (nd.lo <= p && p <= nd.hi) {
      out.push_back({nd.lo, nd.hi});
    }
    // Recurse into children; children at 2*idx+1 and 2*idx+2
    queryPoint(2 * idx + 1, p, out);
    queryPoint(2 * idx + 2, p, out);
  }

public:
  void insert(int lo, int hi) {
    assert(lo <= hi);
    addNode(lo, hi);
  }

  // Erase all intervals matching (lo, hi). Returns true if any found.
  bool erase(int lo, int hi) {
    bool found = false;
    for (size_t i = 0; i < nodes.size(); ++i) {
      if (nodes[i].lo == lo && nodes[i].hi == hi) {
        // Replace with last element
        nodes[i] = nodes.back();
        nodes.pop_back();
        found = true;
        // Rebuild max_hi upward from position i
        int idx = (int)i;
        while (idx > 0) {
          int parent = (idx - 1) / 2;
          nodes[parent].max_hi = nodes[2 * parent + 1].max_hi;
          if (2 * parent + 2 < (int)nodes.size())
            nodes[parent].max_hi = std::max(nodes[parent].max_hi, nodes[2 * parent + 2].max_hi);
          idx = parent;
        }
        if (!nodes.empty())
          nodes[0].max_hi = nodes.empty() ? 0 : nodes[0].max_hi; // root
        // Recompute root max
        if (!nodes.empty()) {
          int best = 0;
          for (auto& n : nodes) best = std::max(best, n.max_hi);
          // Actually just recompute all max_hi via rebuild for correctness
          rebuildMax();
        }
        // One pass: try again from same index (since last moved here)
        return erase(lo, hi) || true;
      }
    }
    if (found) rebuildMax();
    return found;
  }

  // Simpler: rebuild approach for erase
  bool eraseAll(int lo, int hi) {
    std::vector<Node> kept;
    bool found = false;
    for (auto& nd : nodes) {
      if (nd.lo == lo && nd.hi == hi) found = true;
      else kept.push_back(nd);
    }
    nodes = std::move(kept);
    rebuildMax();
    return found;
  }

  // Query: find all intervals overlapping point p
  std::vector<std::pair<int, int>> query(int p) const {
    std::vector<std::pair<int, int>> out;
    if (!nodes.empty()) {
      queryPoint(0, p, out);
    }
    std::sort(out.begin(), out.end());
    return out;
  }

  bool empty() const { return nodes.empty(); }
  size_t size() const { return nodes.size(); }

private:
  // Rebuild max_hi for the entire implicit tree by recomputing bottom-up
  void rebuildMax() {
    // Simple O(n) rebuild: compute max_hi for each node considering its subtree
    // For an implicit binary tree stored in array, child indices are 2i+1, 2i+2
    for (int i = (int)nodes.size() - 1; i >= 0; --i) {
      nodes[i].max_hi = nodes[i].hi;
      int left = 2 * i + 1, right = 2 * i + 2;
      if (left < (int)nodes.size())
        nodes[i].max_hi = std::max(nodes[i].max_hi, nodes[left].max_hi);
      if (right < (int)nodes.size())
        nodes[i].max_hi = std::max(nodes[i].max_hi, nodes[right].max_hi);
    }
  }
};

int main() {
  // Empty tree
  IntervalTree t;
  assert(t.empty());
  assert(t.query(5).empty());

  // Basic insert and query
  t.insert(1, 5);
  t.insert(10, 15);
  t.insert(3, 8);
  t.insert(20, 25);

  // Point 4 overlaps [1,5] and [3,8]
  {
    auto res = t.query(4);
    assert(res.size() == 2);
    assert(res[0] == std::make_pair(1, 5));
    assert(res[1] == std::make_pair(3, 8));
  }

  // Point 10 overlaps [10,15] only
  {
    auto res = t.query(10);
    assert(res.size() == 1);
    assert(res[0] == std::make_pair(10, 15));
  }

  // Point 0 overlaps nothing
  {
    auto res = t.query(0);
    assert(res.empty());
  }

  // Touching endpoint: point 5 overlaps [1,5] and [3,8]
  {
    auto res = t.query(5);
    assert(res.size() == 2);
    assert(res[0] == std::make_pair(1, 5));
    assert(res[1] == std::make_pair(3, 8));
  }

  // Touching endpoint: point 8 overlaps [3,8] only (10 is not overlapping)
  {
    auto res = t.query(8);
    assert(res.size() == 1);
    assert(res[0] == std::make_pair(3, 8));
  }

  // Erase
  {
    bool r = t.eraseAll(3, 8);
    assert(r);
    // Now [1,5], [10,15], [20,25] remain
    assert(t.query(4).size() == 1);
    assert(t.query(4)[0] == std::make_pair(1, 5));
    assert(t.query(6).empty());
    assert(t.query(10).size() == 1);
  }

  // Erase nonexistent
  {
    bool r = t.eraseAll(3, 8);
    assert(!r);
  }

  // Clear and test empty again
  t.eraseAll(1, 5);
  t.eraseAll(10, 15);
  t.eraseAll(20, 25);
  assert(t.empty());
  assert(t.query(0).empty());
  assert(t.query(100).empty());

  std::cout << "All tests passed.\n";
  return 0;
}
