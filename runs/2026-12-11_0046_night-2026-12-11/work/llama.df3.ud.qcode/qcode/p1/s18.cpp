#include <algorithm>
#include <cassert>
#include <iostream>
#include <optional>
#include <vector>

namespace {

struct Interval {
  int lo;
  int hi;
};

struct Node {
  Interval iv;
  int maxHi;
  Node* left;
  Node* right;
  Node(const Interval& i) : iv(i), maxHi(i.hi), left(nullptr), right(nullptr) {}
};

class IntervalTree {
  Node* root;

  static int maxHiOf(const Node* n) { return n ? n->maxHi : INT32_MIN; }

  static void pull(Node* n) {
    if (!n) return;
    n->maxHi = std::max({n->iv.hi, maxHiOf(n->left), maxHiOf(n->right)});
  }

  void clear(Node* n) {
    if (!n) return;
    clear(n->left);
    clear(n->right);
    delete n;
  }

  // Collect all intervals in subtree that overlap [lo, hi] (lo <= hi).
  // Intervals overlap if iv.lo <= hi && iv.hi >= lo.
  void collectOverlappingRange(Node* n, int lo, int hi,
                               std::vector<Interval>& out) const {
    if (!n) return;
    if (n->maxHi < lo) return;  // no interval in this subtree can overlap
    // Check left subtree
    collectOverlappingRange(n->left, lo, hi, out);
    // Check current node
    if (n->iv.lo <= hi && n->iv.hi >= lo) {
      out.push_back(n->iv);
    }
    // Prune right subtree: if n->iv.lo > hi, but subtrees might still have
    // overlapping intervals, so we only skip right if its maxHi < lo.
    if (maxHiOf(n->right) >= lo) {
      collectOverlappingRange(n->right, lo, hi, out);
    }
  }

  Node* insertImpl(Node* node, const Interval& iv) {
    if (!node) return new Node(iv);
    // Insert by lo, then hi (like an ordered BST on intervals)
    if (iv.lo < node->iv.lo || (iv.lo == node->iv.lo && iv.hi < node->iv.hi)) {
      node->left = insertImpl(node->left, iv);
    } else {
      node->right = insertImpl(node->right, iv);
    }
    pull(node);
    return node;
  }

  Node* findMin(Node* n) const {
    while (n && n->left) n = n->left;
    return n;
  }

  Node* eraseImpl(Node* node, const Interval& iv) {
    if (!node) return nullptr;
    if (iv.lo == node->iv.lo && iv.hi == node->iv.hi) {
      // Found the node to erase
      if (!node->left) {
        Node* r = node->right;
        delete node;
        return r;
      }
      if (!node->right) {
        Node* l = node->left;
        delete node;
        return l;
      }
      // Two children: find in-order successor
      Node* succ = findMin(node->right);
      node->iv = succ->iv;
      node->right = eraseImpl(node->right, succ->iv);
    } else if (iv.lo < node->iv.lo ||
               (iv.lo == node->iv.lo && iv.hi < node->iv.hi)) {
      node->left = eraseImpl(node->left, iv);
    } else {
      node->right = eraseImpl(node->right, iv);
    }
    pull(node);
    return node;
  }

  bool contains(Node* n, const Interval& iv) const {
    if (!n) return false;
    if (iv.lo == n->iv.lo && iv.hi == n->iv.hi) return true;
    if (iv.lo < n->iv.lo || (iv.lo == n->iv.lo && iv.hi < n->iv.hi))
      return contains(n->left, iv);
    return contains(n->right, iv);
  }

public:
  IntervalTree() : root(nullptr) {}
  ~IntervalTree() { clear(root); }
  IntervalTree(const IntervalTree&) = delete;
  IntervalTree& operator=(const IntervalTree&) = delete;

  void insert(const Interval& iv) { root = insertImpl(root, iv); }

  bool erase(const Interval& iv) {
    if (!contains(root, iv)) return false;
    root = eraseImpl(root, iv);
    return true;
  }

  // Query all intervals that contain the given point (overlap a single point p).
  // An interval [lo, hi] contains point p iff lo <= p && hi >= p.
  std::vector<Interval> queryPoint(int p) const {
    std::vector<Interval> result;
    collectOverlappingRange(root, p, p, result);
    return result;
  }

  // Query all intervals that overlap with [lo, hi]
  std::vector<Interval> queryOverlap(int lo, int hi) const {
    std::vector<Interval> result;
    if (lo > hi) std::swap(lo, hi);
    collectOverlappingRange(root, lo, hi, result);
    return result;
  }

  bool empty() const { return root == nullptr; }

  int size() const {
    int count = 0;
    std::function<void(Node*)> dfs = [&](Node* n) {
      if (!n) return;
      ++count;
      dfs(n->left);
      dfs(n->right);
    };
    dfs(root);
    return count;
  }
};

}  // namespace

int main() {
  // Test: empty tree
  {
    IntervalTree t;
    assert(t.empty());
    assert(t.queryPoint(5).empty());
    assert(t.queryOverlap(1, 10).empty());
    assert(!t.erase({1, 5}));
  }

  // Test: basic insert and query
  {
    IntervalTree t;
    t.insert({1, 5});
    t.insert({3, 8});
    t.insert({6, 10});
    t.insert({12, 15});
    assert(!t.empty());

    // Point 2: only [1,5] overlaps
    auto r = t.queryPoint(2);
    assert(r.size() == 1);
    assert(r[0].lo == 1 && r[0].hi == 5);

    // Point 4: [1,5] and [3,8] overlap
    r = t.queryPoint(4);
    assert(r.size() == 2);

    // Point 7: [3,8] and [6,10] overlap
    r = t.queryPoint(7);
    assert(r.size() == 2);

    // Point 11: nothing overlaps (gap between 10 and 12)
    r = t.queryPoint(11);
    assert(r.empty());

    // Point 13: [12,15] overlaps
    r = t.queryPoint(13);
    assert(r.size() == 1);
    assert(r[0].lo == 12 && r[0].hi == 15);
  }

  // Test: touching endpoints
  {
    IntervalTree t;
    t.insert({1, 5});
    t.insert({5, 10});
    t.insert({10, 15});

    // Point 5: [1,5] and [5,10] both contain it (endpoints inclusive)
    auto r = t.queryPoint(5);
    assert(r.size() == 2);

    // Point 10: [5,10] and [10,15] both contain it
    r = t.queryPoint(10);
    assert(r.size() == 2);

    // Point 0: nothing
    r = t.queryPoint(0);
    assert(r.empty());

    // Point 15: [10,15]
    r = t.queryPoint(15);
    assert(r.size() == 1);
  }

  // Test: erase
  {
    IntervalTree t;
    t.insert({1, 5});
    t.insert({3, 8});
    t.insert({6, 10});
    t.insert({12, 15});

    assert(t.erase({3, 8}));
    assert(!t.erase({3, 8}));  // double erase fails

    // Point 4: only [1,5] now (removed [3,8])
    auto r = t.queryPoint(4);
    assert(r.size() == 1);
    assert(r[0].lo == 1 && r[0].hi == 5);

    // Point 7: [6,10] remains
    r = t.queryPoint(7);
    assert(r.size() == 1);
    assert(r[0].lo == 6 && r[0].hi == 10);

    // Erase all
    assert(t.erase({1, 5}));
    assert(t.erase({6, 10}));
    assert(t.erase({12, 15}));
    assert(t.empty());
    assert(t.queryPoint(5).empty());
  }

  // Test: erase from empty / single-element tree
  {
    IntervalTree t;
    assert(!t.erase({1, 1}));

    t.insert({3, 7});
    assert(t.size() == 1);
    assert(t.erase({3, 7}));
    assert(t.empty());
  }

  // Test: overlapping interval queries (range query)
  {
    IntervalTree t;
    t.insert({1, 4});
    t.insert({3, 6});
    t.insert({8, 10});
    t.insert({10, 12});

    // Overlap with [5, 9]: [3,6] and [8,10]
    auto r = t.queryOverlap(5, 9);
    assert(r.size() == 2);

    // Overlap with [1, 100]: all
    r = t.queryOverlap(1, 100);
    assert(r.size() == 4);
  }

  std::cout << "All tests passed." << std::endl;
  return 0;
}
