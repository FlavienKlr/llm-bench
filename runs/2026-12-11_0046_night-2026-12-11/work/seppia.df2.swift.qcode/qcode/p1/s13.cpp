#include <algorithm>
#include <cassert>
#include <string>
#include <vector>

class IntervalTree {
  struct Node {
    int lo, hi;
    int maxHi;
    Node *left, *right;
    Node(int l, int h) : lo(l), hi(h), maxHi(h), left(nullptr), right(nullptr) {}
  };

  Node *root = nullptr;

  static Node *insert(Node *nd, int lo, int hi) {
    if (!nd) return new Node(lo, hi);
    if (lo <= nd->lo) {
      nd->left = insert(nd->left, lo, hi);
    } else {
      nd->right = insert(nd->right, lo, hi);
    }
    nd->maxHi = std::max({nd->maxHi, nd->left ? nd->left->maxHi : nd->hi,
                          nd->right ? nd->right->maxHi : nd->hi});
    return nd;
  }

  static Node *minNode(Node *nd) {
    while (nd->left) nd = nd->left;
    return nd;
  }

  static Node *erase(Node *nd, int lo, int hi) {
    if (!nd) return nullptr;
    if (lo < nd->lo) {
      nd->left = erase(nd->left, lo, hi);
    } else if (lo > nd->lo) {
      nd->right = erase(nd->right, lo, hi);
    } else {
      if (nd->hi == hi) {
        if (!nd->left) { auto r = nd->right; delete nd; return r; }
        if (!nd->right) { auto l = nd->left; delete nd; return l; }
        auto *succ = minNode(nd->right);
        nd->lo = succ->lo; nd->hi = succ->hi;
        nd->right = erase(nd->right, succ->lo, succ->hi);
      } else {
        nd->right = erase(nd->right, lo, hi);
      }
    }
    if (!nd) return nullptr;
    nd->maxHi = nd->hi;
    if (nd->left) nd->maxHi = std::max(nd->maxHi, nd->left->maxHi);
    if (nd->right) nd->maxHi = std::max(nd->maxHi, nd->right->maxHi);
    return nd;
  }

  static void query(const Node *nd, int pt, std::vector<std::pair<int,int>> &out) {
    if (!nd) return;
    if (nd->maxHi < pt) return;
    if (nd->left) query(nd->left, pt, out);
    if (nd->lo <= pt && pt <= nd->hi) out.push_back({nd->lo, nd->hi});
    if (nd->lo > pt) return;
    if (nd->right) query(nd->right, pt, out);
  }

  static void destroy(Node *nd) {
    if (!nd) return;
    destroy(nd->left); destroy(nd->right); delete nd;
  }

public:
  ~IntervalTree() { destroy(root); }

  void insert(int lo, int hi) { root = insert(root, lo, hi); }
  void erase(int lo, int hi)  { root = erase(root, lo, hi); }

  std::vector<std::pair<int,int>> query(int pt) const {
    std::vector<std::pair<int,int>> res;
    query(root, pt, res);
    return res;
  }
};

static bool hasPair(const std::vector<std::pair<int,int>> &v,
                    int lo, int hi) {
  return std::find(v.begin(), v.end(), std::make_pair(lo, hi)) != v.end();
}

int main() {
  {
    // empty tree
    IntervalTree t;
    auto r = t.query(0);
    assert(r.empty());
  }
  {
    // basic overlaps
    IntervalTree t;
    t.insert(1, 5);
    t.insert(3, 8);
    t.insert(10, 15);
    auto r = t.query(4);
    assert(hasPair(r, 1, 5) && hasPair(r, 3, 8));
    assert(r.size() == 2);
  }
  {
    // touching endpoints (closed intervals: 3,8 and 8,12 share point 8)
    IntervalTree t;
    t.insert(3, 8);
    t.insert(8, 12);
    auto r = t.query(8);
    assert(hasPair(r, 3, 8) && hasPair(r, 8, 12));
    assert(r.size() == 2);
  }
  {
    // point just outside all intervals
    IntervalTree t;
    t.insert(3, 8);
    t.insert(8, 12);
    auto r = t.query(2);
    assert(r.empty());
  }
  {
    // erase
    IntervalTree t;
    t.insert(1, 5);
    t.insert(3, 8);
    t.erase(3, 8);
    auto r = t.query(4);
    assert(hasPair(r, 1, 5));
    assert(!hasPair(r, 3, 8));
    assert(r.size() == 1);
  }
  {
    // erase down to empty
    IntervalTree t;
    t.insert(2, 4);
    t.erase(2, 4);
    assert(t.query(3).empty());
  }
  return 0;
}
