#include <algorithm>
#include <cassert>
#include <set>
#include <utility>
#include <vector>

struct IntervalTree {
  // Each node stores an interval and the max endpoint in its subtree.
  struct Node {
    int lo, hi;
    int maxHi;
    Node* left;
    Node* right;
    Node(int l, int h)
        : lo(l), hi(h), maxHi(h), left(nullptr), right(nullptr) {}
  };

  Node* root;

  IntervalTree() : root(nullptr) {}
  ~IntervalTree() { destroy(root); }

  static int maxHi(Node* n) { return n ? n->maxHi : INT32_MIN; }
  static int max(int a, int b) { return a > b ? a : b; }

  void fix(Node* n) {
    n->maxHi = max(n->hi, max(maxHi(n->left), maxHi(n->right)));
  }

  void destroy(Node* n) {
    if (!n) return;
    destroy(n->left);
    destroy(n->right);
    delete n;
  }

  Node* rotateRight(Node* y) {
    Node* x = y->left;
    y->left = x->right;
    x->right = y;
    fix(y);
    fix(x);
    return x;
  }

  Node* rotateLeft(Node* x) {
    Node* y = x->right;
    x->right = y->left;
    y->left = x;
    fix(x);
    fix(y);
    return y;
  }

  int balanceFactor(Node* n) {
    if (!n) return 0;
    int lh = height(n->left);
    int rh = height(n->right);
    return lh - rh;
  }

  static int height(Node* n) {
    if (!n) return 0;
    return 1 + std::max(height(n->left), height(n->right));
  }

  Node* balance(Node* n) {
    fix(n);
    int bf = balanceFactor(n);
    if (bf > 1) {
      if (balanceFactor(n->left) < 0) n->left = rotateLeft(n->left);
      return rotateRight(n);
    }
    if (bf < -1) {
      if (balanceFactor(n->right) > 0) n->right = rotateRight(n->right);
      return rotateLeft(n);
    }
    return n;
  }

  void insert(int lo, int hi) {
    root = insert(root, lo, hi);
  }

  Node* insert(Node* n, int lo, int hi) {
    if (!n) return new Node(lo, hi);
    if (lo <= n->lo)
      n->left = insert(n->left, lo, hi);
    else
      n->right = insert(n->right, lo, hi);
    return balance(n);
  }

  void erase(int lo, int hi) {
    root = erase(root, lo, hi);
  }

  Node* erase(Node* n, int lo, int hi) {
    if (!n) return nullptr;
    if (lo == n->lo && hi == n->hi) {
      if (!n->left) {
        delete n;
        return n->right;
      }
      if (!n->right) {
        delete n;
        return n->left;
      }
      // Find in-order successor
      Node* succ = n->right;
      while (succ->left) succ = succ->left;
      n->lo = succ->lo;
      n->hi = succ->hi;
      n->right = erase(n->right, succ->lo, succ->hi);
    } else if (lo <= n->lo) {
      n->left = erase(n->left, lo, hi);
    } else {
      n->right = erase(n->right, lo, hi);
    }
    return balance(n);
  }

  // Collect all intervals whose [lo, hi] overlaps point p, i.e. lo <= p <= hi.
  void query(int p, std::vector<std::pair<int,int>>& out) const {
    query(root, p, out);
  }

  void query(Node* n, int p, std::vector<std::pair<int,int>>& out) const {
    if (!n) return;
    if (maxHi(n) < p) return;
    query(n->left, p, out);
    if (n->lo <= p && p <= n->hi)
      out.emplace_back(n->lo, n->hi);
    if (n->lo > p) return;
    query(n->right, p, out);
  }
};

int main() {
  // Empty tree query
  {
    IntervalTree t;
    std::vector<std::pair<int,int>> res;
    t.query(5, res);
    assert(res.empty());
  }

  // Basic overlaps
  {
    IntervalTree t;
    t.insert(1, 5);
    t.insert(3, 8);
    t.insert(10, 15);
    std::vector<std::pair<int,int>> res;
    t.query(4, res);
    std::sort(res.begin(), res.end());
    assert(res.size() == 2);
    assert(res[0] == std::make_pair(1, 5));
    assert(res[1] == std::make_pair(3, 8));
  }

  // Touching endpoints (inclusive overlap: [a,b] overlaps p if a<=p<=b)
  {
    IntervalTree t;
    t.insert(1, 5);
    t.insert(5, 10);
    std::vector<std::pair<int,int>> res;
    t.query(5, res);
    std::sort(res.begin(), res.end());
    assert(res.size() == 2);
    assert(res[0] == std::make_pair(1, 5));
    assert(res[1] == std::make_pair(5, 10));
  }

  // Point outside all intervals
  {
    IntervalTree t;
    t.insert(1, 3);
    t.insert(7, 9);
    std::vector<std::pair<int,int>> res;
    t.query(5, res);
    assert(res.empty());
  }

  // Erase
  {
    IntervalTree t;
    t.insert(1, 5);
    t.insert(3, 8);
    t.insert(10, 15);
    t.erase(3, 8);
    std::vector<std::pair<int,int>> res;
    t.query(4, res);
    std::sort(res.begin(), res.end());
    assert(res.size() == 1);
    assert(res[0] == std::make_pair(1, 5));
  }

  // Erase everything, then query empty
  {
    IntervalTree t;
    t.insert(1, 5);
    t.erase(1, 5);
    std::vector<std::pair<int,int>> res;
    t.query(3, res);
    assert(res.empty());
  }

  return 0;
}
