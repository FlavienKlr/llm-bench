#include <algorithm>
#include <cassert>
#include <iostream>
#include <string>
#include <vector>

struct Interval {
  int low, high;
};

namespace std {
template <> struct less<Interval> {
  bool operator()(const Interval &a, const Interval &b) const {
    return a.low < b.low || (a.low == b.low && a.high < b.high);
  }
};
} // namespace std

struct Node {
  Interval iv;
  int maxHigh;
  Node *left, *right;
  Node(const Interval &i)
      : iv(i), maxHigh(i.high), left(nullptr), right(nullptr) {}
};

class IntervalTree {
public:
  IntervalTree() : root(nullptr) {}
  ~IntervalTree() { destroy(root); }

  void insert(Interval iv) { root = insert(root, iv); }

  bool erase(const Interval &iv) {
    bool found = contains(root, iv);
    if (found)
      root = erase(root, iv);
    return found;
  }

  std::vector<Interval> queryPoint(int p) const {
    std::vector<Interval> res;
    queryPoint(root, p, res);
    return res;
  }

  bool empty() const { return root == nullptr; }

  size_t size() const { return nodeCount; }

private:
  Node *root;
  size_t nodeCount = 0;

  static void destroy(Node *n) {
    if (!n)
      return;
    destroy(n->left);
    destroy(n->right);
    delete n;
  }

  static int maxVal(int a, int b) { return a > b ? a : b; }

  static Node *rotateRight(Node *y) {
    Node *x = y->left;
    y->left = x->right;
    x->right = y;
    x->maxHigh = maxVal(y->maxHigh, y->iv.high);
    y->maxHigh = maxVal(y->left ? y->left->maxHigh : INT32_MIN, y->iv.high);
    return x;
  }

  static Node *rotateLeft(Node *x) {
    Node *y = x->right;
    x->right = y->left;
    y->left = x;
    y->maxHigh = maxVal(x->maxHigh, x->iv.high);
    x->maxHigh = maxVal(x->right ? x->right->maxHigh : INT32_MIN, x->iv.high);
    return y;
  }

  Node *insert(Node *node, const Interval &iv) {
    if (!node) {
      ++nodeCount;
      return new Node(iv);
    }
    if (iv.low <= node->iv.low)
      node->left = insert(node->left, iv);
    else
      node->right = insert(node->right, iv);
    node->maxHigh = maxVal(node->maxHigh, iv.high);
    // Simple balancing using AVL-like logic
    int balance = getBalance(node);
    if (balance > 1 && iv.low <= node->left->iv.low)
      return rotateRight(node);
    if (balance < -1 && iv.low >= node->right->iv.low)
      return rotateLeft(node);
    if (balance > 1 && iv.low > node->left->iv.low) {
      node->left = rotateLeft(node->left);
      return rotateRight(node);
    }
    if (balance < -1 && iv.low < node->right->iv.low) {
      node->right = rotateRight(node->right);
      return rotateLeft(node);
    }
    return node;
  }

  static int height(Node *n) { return n ? 1 + std::max(height(n->left), height(n->right)) : 0; }

  static int getBalance(Node *n) { return n ? height(n->left) - height(n->right) : 0; }

  static bool contains(Node *node, const Interval &iv) {
    if (!node)
      return false;
    if (node->iv.low == iv.low && node->iv.high == iv.high)
      return true;
    return contains(node->left, iv) || contains(node->right, iv);
  }

  Node *erase(Node *node, const Interval &iv) {
    if (!node)
      return nullptr;
    if (iv.low < node->iv.low) {
      node->left = erase(node->left, iv);
    } else if (iv.low > node->iv.low) {
      node->right = erase(node->right, iv);
    } else if (iv.high == node->iv.high) {
      // Found the node to delete
      --nodeCount;
      if (!node->left) {
        Node *r = node->right;
        delete node;
        return r;
      }
      if (!node->right) {
        Node *r = node->left;
        delete node;
        return r;
      }
      // Two children: find in-order successor (min of right subtree)
      Node *succ = node->right;
      while (succ->left)
        succ = succ->left;
      node->iv = succ->iv;
      node->right = erase(node->right, succ->iv);
    } else {
      node->right = erase(node->right, iv);
    }
    if (!node)
      return nullptr;
    // Update maxHigh
    node->maxHigh = node->iv.high;
    if (node->left && node->left->maxHigh > node->maxHigh)
      node->maxHigh = node->left->maxHigh;
    if (node->right && node->right->maxHigh > node->maxHigh)
      node->maxHigh = node->right->maxHigh;

    int balance = getBalance(node);
    if (balance > 1 && getBalance(node->left) >= 0)
      return rotateRight(node);
    if (balance > 1 && getBalance(node->left) < 0) {
      node->left = rotateLeft(node->left);
      return rotateRight(node);
    }
    if (balance < -1 && getBalance(node->right) <= 0)
      return rotateLeft(node);
    if (balance < -1 && getBalance(node->right) > 0) {
      node->right = rotateRight(node->right);
      return rotateLeft(node);
    }
    return node;
  }

  static void queryPoint(Node *node, int p, std::vector<Interval> &res) {
    if (!node)
      return;
    if (p < node->maxHigh) {
      queryPoint(node->left, p, res);
      if (node->iv.low <= p && p <= node->iv.high)
        res.push_back(node->iv);
      if (node->iv.low <= p)
        queryPoint(node->right, p, res);
    }
  }
};

int main() {
  // Test empty tree
  IntervalTree tree;
  assert(tree.empty());
  assert(tree.queryPoint(0).empty());
  assert(!tree.erase({5, 10}));

  // Insert intervals
  tree.insert({1, 5});
  tree.insert({3, 8});
  tree.insert({6, 10});
  tree.insert({12, 15});
  tree.insert({8, 9});

  // Query point 4: should find [1,5] and [3,8]
  {
    auto res = tree.queryPoint(4);
    bool found15 = false, found38 = false;
    for (auto &iv : res) {
      if (iv.low == 1 && iv.high == 5)
        found15 = true;
      if (iv.low == 3 && iv.high == 8)
        found38 = true;
    }
    assert(found15 && found38);
  }

  // Query point 6: should find [3,8], [6,10]
  {
    auto res = tree.queryPoint(6);
    bool found38 = false, found610 = false;
    for (auto &iv : res) {
      if (iv.low == 3 && iv.high == 8)
        found38 = true;
      if (iv.low == 6 && iv.high == 10)
        found610 = true;
    }
    assert(found38 && found610);
  }

  // Query touching endpoint: point 8 should find [3,8],[6,10],[8,9]
  {
    auto res = tree.queryPoint(8);
    bool found38 = false, found610 = false, found89 = false;
    for (auto &iv : res) {
      if (iv.low == 3 && iv.high == 8)
        found38 = true;
      if (iv.low == 6 && iv.high == 10)
        found610 = true;
      if (iv.low == 8 && iv.high == 9)
        found89 = true;
    }
    assert(found38 && found610 && found89);
  }

  // Point not overlapping any interval
  {
    auto res = tree.queryPoint(20);
    assert(res.empty());
  }

  // Erase test
  assert(tree.erase({1, 5}));
  assert(tree.size() == 4);
  {
    auto res = tree.queryPoint(4);
    for (auto &iv : res)
      assert(!(iv.low == 1 && iv.high == 5));
  }

  // Erase non-existent
  assert(!tree.erase({100, 200}));

  // Erase from empty tree
  IntervalTree empty;
  assert(!empty.erase({1, 2}));

  std::cout << "All tests passed.\n";
  return 0;
}
