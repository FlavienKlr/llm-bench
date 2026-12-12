#include <algorithm>
#include <cassert>
#include <cstdio>
#include <optional>
#include <utility>
#include <vector>

class IntervalTree {
  struct Node {
    std::pair<int,int> interval;
    int max_end;
    Node* left = nullptr;
    Node* right = nullptr;
    int size = 1;
  };

  Node* root_ = nullptr;

  static int sz(Node* n) { return n ? n->size : 0; }
  static void upd(Node* n) {
    if (!n) return;
    n->size = 1 + sz(n->left) + sz(n->right);
    n->max_end = n->interval.second;
    if (n->left)  n->max_end = std::max(n->max_end, n->left->max_end);
    if (n->right) n->max_end = std::max(n->max_end, n->right->max_end);
  }

  static Node* clone(Node* n) {
    if (!n) return nullptr;
    Node* c = new Node{n->interval, n->max_end, n->left, n->right, n->size};
    return c;
  }

  Node* insert(Node* node, std::pair<int,int> iv) {
    if (!node) return new Node{iv, iv.second, nullptr, nullptr, 1};
    if (iv.first <= node->interval.first)
      node->right = insert(node->right, iv);
    else
      node->left = insert(node->left, iv);
    upd(node);
    return node;
  }

  Node* eraseNode(Node* node, std::pair<int,int> iv) {
    if (!node) return nullptr;
    if (iv == node->interval) {
      if (!node->left)  { auto r = node->right; delete node; return r; }
      if (!node->right) { auto r = node->left;  delete node; return r; }
      Node* succ = node->right;
      while (succ->left) succ = succ->left;
      node->interval = succ->interval;
      node->right = eraseNode(node->right, succ->interval);
    } else if (iv.first <= node->interval.first) {
      node->left = eraseNode(node->left, iv);
    } else {
      node->right = eraseNode(node->right, iv);
    }
    upd(node);
    return node;
  }

  void collect(Node* node, int pt, std::vector<std::pair<int,int>>& out) const {
    if (!node) return;
    if (node->max_end < pt) return;
    collect(node->left, pt, out);
    if (node->interval.first <= pt && pt <= node->interval.second)
      out.push_back(node->interval);
    if (pt <= node->interval.first)
      collect(node->right, pt, out);
  }

  void clear(Node* node) {
    if (!node) return;
    clear(node->left);
    clear(node->right);
    delete node;
  }

public:
  IntervalTree() = default;
  ~IntervalTree() { clear(root_); }
  IntervalTree(const IntervalTree&) = delete;
  IntervalTree& operator=(const IntervalTree&) = delete;

  void insert(std::pair<int,int> iv) { root_ = insert(root_, iv); }
  void erase(std::pair<int,int> iv)  { root_ = eraseNode(root_, iv); }

  std::vector<std::pair<int,int>> query(int pt) const {
    std::vector<std::pair<int,int>> res;
    collect(root_, pt, res);
    return res;
  }

  bool empty() const { return root_ == nullptr; }
};

int main() {
  // Empty tree
  {
    IntervalTree t;
    assert(t.empty());
    assert(t.query(0).empty());
    assert(t.query(-100).empty());
    assert(t.query(999).empty());
  }

  // Basic overlaps and non-overlaps
  {
    IntervalTree t;
    t.insert({1, 5});
    t.insert({3, 8});
    t.insert({10, 15});
    t.insert({2, 3});
    t.insert({6, 6});
    assert(!t.empty());

    auto r = t.query(0);
    assert(r.empty());

    r = t.query(1);
    assert(r.size() == 1);

    r = t.query(3);
    assert(r.size() == 3); // [1,5],[3,8],[2,3]

    r = t.query(6);
    assert(r.size() == 2); // [3,8],[6,6]

    r = t.query(10);
    assert(r.size() == 1); // [10,15]

    r = t.query(16);
    assert(r.empty());
  }

  // Touching endpoints (closed intervals)
  {
    IntervalTree t;
    t.insert({1, 3});
    t.insert({3, 6});
    t.insert({6, 10});
    t.insert({10, 20});

    auto r = t.query(2);
    assert(r.size() == 1);

    r = t.query(3);
    assert(r.size() == 2); // [1,3] and [3,6] touch at 3

    r = t.query(6);
    assert(r.size() == 2); // [3,6] and [6,10]

    r = t.query(10);
    assert(r.size() == 2); // [6,10] and [10,20]

    r = t.query(0);
    assert(r.empty());

    r = t.query(21);
    assert(r.empty());
  }

  // Single-element interval
  {
    IntervalTree t;
    t.insert({5, 5});
    assert(t.query(5).size() == 1);
    assert(t.query(4).empty());
    assert(t.query(6).empty());
  }

  // Erase basic
  {
    IntervalTree t;
    t.insert({1, 5});
    t.insert({3, 8});
    t.insert({10, 15});
    t.insert({2, 3});
    t.insert({6, 6});

    t.erase({3, 8});
    auto r = t.query(7);
    assert(r.empty()); // was the only interval covering 7

    r = t.query(3);
    assert(r.size() == 2); // [1,5],[2,3] still cover 3

    t.erase({1, 5});
    r = t.query(3);
    assert(r.size() == 1); // only [2,3]

    t.erase({2, 3});
    t.erase({6, 6});
    r = t.query(3);
    assert(r.empty());

    t.erase({10, 15});
    assert(t.empty());
  }

  // Erase root
  {
    IntervalTree t;
    t.insert({10, 20});
    t.insert({5,  15});
    t.insert({25, 30});
    t.erase({10, 20});
    assert(t.query(10).size() == 1); // [5,15]
    assert(t.query(25).size() == 1); // [25,30]
    t.erase({5, 15});
    t.erase({25, 30});
    assert(t.empty());
  }

  // Duplicate intervals
  {
    IntervalTree t;
    t.insert({1, 10});
    t.insert({1, 10});
    t.insert({1, 10});

    auto r = t.query(5);
    assert(r.size() == 3);

    t.erase({1, 10});
    r = t.query(5);
    assert(r.size() == 2);

    t.erase({1, 10});
    r = t.query(5);
    assert(r.size() == 1);

    t.erase({1, 10});
    assert(t.empty());
  }

  std::puts("All tests passed.");
  return 0;
}
