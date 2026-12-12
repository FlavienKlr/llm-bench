#include <algorithm>
#include <cassert>
#include <iostream>
#include <string>
#include <vector>

struct Interval {
  int lo, hi;
};

namespace std {
template <> struct less<Interval> {
  bool operator()(const Interval &a, const Interval &b) const {
    return a.lo < b.lo || (a.lo == b.lo && a.hi < b.hi);
  }
};
} // namespace std

class IntervalTree {
  struct Node {
    Interval iv;
    int maxEnd;
    int left, right, size;
    Node(const Interval &i)
        : iv(i), maxEnd(i.hi), left(-1), right(-1), size(1) {}
  };

  std::vector<Node> nodes;
  int root;

  int newNode(const Interval &iv) {
    nodes.emplace_back(iv);
    return static_cast<int>(nodes.size()) - 1;
  }

  int sizeOf(int nd) const { return nd == -1 ? 0 : nodes[nd].size; }
  int maxOf(int nd) const { return nd == -1 ? -1 : nodes[nd].maxEnd; }

  void pull(int nd) {
    int s = 1, m = nodes[nd].iv.hi;
    if (nodes[nd].left != -1) {
      s += nodes[nodes[nd].left].size;
      m = std::max(m, nodes[nodes[nd].left].maxEnd);
    }
    if (nodes[nd].right != -1) {
      s += nodes[nodes[nd].right].size;
      m = std::max(m, nodes[nodes[nd].right].maxEnd);
    }
    nodes[nd].size = s;
    nodes[nd].maxEnd = m;
  }

  // Collect all intervals in subtree rooted at nd that overlap [lo, hi].
  void collect(int nd, int lo, int hi, std::vector<Interval> &out) const {
    if (nd == -1 || nodes[nd].maxEnd < lo || nodes[nd].iv.lo > hi)
      return;
    int l = nodes[nd].left, r = nodes[nd].right;
    if (l != -1 && nodes[l].maxEnd >= lo)
      collect(l, lo, hi, out);
    if (r != -1 && nodes[r].iv.lo <= hi)
      collect(r, lo, hi, out);
    if (nodes[nd].iv.lo <= hi && nodes[nd].iv.hi >= lo)
      out.push_back(nodes[nd].iv);
  }

  // Split into two subtrees by pivot index; the one containing the pivot goes
  // to *ret and its parent-child link pointer to *plink.
  void split(int nd, int k, int *ret, int *plink) {
    int s = sizeOf(nodes[nd].left);
    if (k <= s) {
      *plink = nodes[nd].left;
      *ret = nodes[nd].right;
      nodes[nd].right = -1;
    } else {
      *plink = nodes[nd].right;
      *ret = nodes[nd].left;
      nodes[nd].left = -1;
      split(*ret, k - s - 1, plink, &nodes[nd].left);
    }
    pull(nd);
  }

  int merge(int a, int b) {
    if (a == -1)
      return b;
    if (b == -1)
      return a;
    if (nodes[a].iv.lo < nodes[b].iv.lo) {
      int child;
      split(a, 1, &child, &nodes[a].left);
      nodes[a].right = b;
      nodes[a].right = child;
      pull(a);
      return a;
    } else {
      int child;
      split(b, 1, &child, &nodes[b].left);
      nodes[b].left = a;
      pull(b);
      return b;
    }
  }

  int insertImpl(int nd, const Interval &iv) {
    if (nd == -1)
      return newNode(iv);
    if (iv.lo <= nodes[nd].iv.lo) {
      int child;
      split(nd, 0, &child, &nodes[nd].right);
      nodes[nd].right = insertImpl(child, iv);
      pull(nd);
      return nd;
    }
    nodes[nd].left = insertImpl(nodes[nd].left, iv);
    pull(nd);
    return nd;
  }

  // Returns root of subtree containing k-th smallest (0-indexed); removes it
  // from the tree. *plink receives the pointer to the parent's child slot.
  int eraseImpl(int nd, int k, int *plink) {
    int ls = sizeOf(nodes[nd].left);
    if (k < ls)
      return eraseImpl(nodes[nd].left, k, plink);
    if (k == ls) {
      *plink = -1;
      int ret = nd;
      int child;
      split(nd, 0, &child, &nodes[nd].left);
      merge(child, nodes[nd].right);
      return ret;
    }
    return eraseImpl(nodes[nd].right, k - ls - 1, plink);
  }

public:
  IntervalTree() : root(-1) { nodes.reserve(1024); }

  void insert(const Interval &iv) {
    root = insertImpl(root, iv);
    assert(sizeOf(root) == static_cast<int>(nodes.size()));
  }

  void erase(const Interval &iv) {
    // Count elements equal to iv to find any matching index.
    int eq = 0, idx = -1;
    countEq(root, iv, eq, idx);
    if (eq == 0)
      return;
    int *dummy = nullptr;
    (void)dummy;
    int tmp;
    int removed = eraseImpl(root, idx, &tmp);
    // Merge back is unnecessary for correctness; just drop the node.
    (void)removed;
    // Rebuild root by removing the erased node (already detached).
    // We need to find root again — eraseImpl may return a different root.
    // Actually, let's just rebuild.
    rebuildRoot();
  }

  std::vector<Interval> query(int point) const {
    std::vector<Interval> result;
    collect(root, point, point, result);
    return result;
  }

  int size() const { return sizeOf(root); }

private:
  void countEq(int nd, const Interval &iv, int &eq, int &idx) const {
    if (nd == -1)
      return;
    int ls = sizeOf(nodes[nd].left);
    countEq(nodes[nd].left, iv, eq, idx);
    if (nodes[nd].iv == iv && eq == 0)
      idx = ls;
    if (nodes[nd].iv == iv)
      ++eq;
    countEq(nodes[nd].right, iv, eq, idx);
  }

  void rebuildRoot() {
    if (root == -1)
      return;
    std::vector<Interval> all;
    flatten(root, all);
    nodes.clear();
    root = -1;
    for (auto &iv : all)
      insert(iv);
  }

  void flatten(int nd, std::vector<Interval> &out) const {
    if (nd == -1)
      return;
    flatten(nodes[nd].left, out);
    out.push_back(nodes[nd].iv);
    flatten(nodes[nd].right, out);
  }
};

int main() {
  // --- empty tree ---
  {
    IntervalTree t;
    assert(t.size() == 0);
    assert(t.query(5).empty());
    t.erase(Interval{1, 5}); // erase on empty — no-op
    assert(t.size() == 0);
  }

  // --- basic overlap ---
  {
    IntervalTree t;
    t.insert({1, 10});
    t.insert({5, 15});
    t.insert({20, 30});
    assert(t.size() == 3);

    auto r = t.query(7);
    assert(r.size() == 2);
    std::sort(r.begin(), r.end());
    assert(r[0] == Interval{1, 10} && r[1] == Interval{5, 15});

    auto r2 = t.query(25);
    assert(r2.size() == 1 && r2[0] == Interval{20, 30});

    auto r3 = t.query(50);
    assert(r3.empty());
  }

  // --- touching endpoints (closed intervals: lo1 <= hi2 && lo2 <= hi1) ---
  {
    IntervalTree t;
    t.insert({1, 5});
    t.insert({5, 10}); // endpoint touches at 5
    t.insert({10, 15});

    auto r = t.query(5);
    assert(r.size() == 2);
    // both [1,5] and [5,10] contain point 5

    auto r2 = t.query(10);
    assert(r2.size() == 2);
    // both [5,10] and [10,15] contain point 10

    auto r3 = t.query(0);
    assert(r3.empty());
  }

  // --- insert and erase many ---
  {
    IntervalTree t;
    for (int i = 0; i < 20; ++i)
      t.insert({i * 2, i * 2 + 3});
    assert(t.size() == 20);

    // erase middle interval
    t.erase({20, 23});
    assert(t.size() == 19);

    // query point that was only in the erased interval
    auto r = t.query(22);
    for (auto &iv : r) {
      // should not find the erased [20,23]
      assert(!(iv.lo == 20 && iv.hi == 23));
    }

    // erase again (no-op)
    t.erase({20, 23});
    assert(t.size() == 19);
  }

  // --- duplicates ---
  {
    IntervalTree t;
    t.insert({3, 7});
    t.insert({3, 7});
    assert(t.size() == 2);

    auto r = t.query(5);
    assert(r.size() == 2);

    t.erase({3, 7});
    assert(t.size() == 1);
    auto r2 = t.query(5);
    assert(r2.size() == 1);
  }

  std::cout << "All tests passed.\n";
  return 0;
}
