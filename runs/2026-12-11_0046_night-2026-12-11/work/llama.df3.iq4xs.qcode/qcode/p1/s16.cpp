#include <algorithm>
#include <cassert>
#include <iostream>
#include <string>
#include <vector>

struct Interval {
  int lo, hi;
};

bool cmpIv(const Interval &a, const Interval &b) {
  return a.lo < b.lo || (a.lo == b.lo && a.hi < b.hi);
}

struct Node {
  Interval iv;
  int maxHi;
  Node *left = nullptr, *right = nullptr;
  Node(const Interval &i) : iv(i), maxHi(i.hi) {}
};

class IntervalTree {
  Node *root = nullptr;
  int sz = 0;

  void upd(Node *n) {
    n->maxHi = n->iv.hi;
    if (n->left) n->maxHi = std::max(n->maxHi, n->left->maxHi);
    if (n->right) n->maxHi = std::max(n->maxHi, n->right->maxHi);
  }

  Node *rb(const Interval &iv) {
    if (!root) {
      root = new Node(iv);
      sz++;
      return root;
    }
    Node *cur = root;
    while (cur) {
      if (iv.lo <= cur->iv.lo) {
        if (!cur->left) {
          cur->left = new Node(iv);
          sz++;
          break;
        }
        cur = cur->left;
      } else {
        if (!cur->right) {
          cur->right = new Node(iv);
          sz++;
          break;
        }
        cur = cur->right;
      }
    }
    while (cur) {
      cur->maxHi = std::max(cur->maxHi, iv.hi);
      cur = cur->left ? cur->left : cur->right;
    }
    // Rebuild max values bottom-up
    rebuild();
    return root;
  }

  void rebuild() {
    // Simple recursive rebuild of max values
    std::function<void(Node *)> rec = [&](Node *n) {
      if (!n) return;
      rec(n->left);
      rec(n->right);
      n->maxHi = n->iv.hi;
      if (n->left) n->maxHi = std::max(n->maxHi, n->left->maxHi);
      if (n->right) n->maxHi = std::max(n->maxHi, n->right->maxHi);
    };
    rec(root);
  }

  Node *minNode(Node *n) {
    while (n && n->left) n = n->left;
    return n;
  }

  void queryPoint(Node *n, int pt, std::vector<Interval> &out) const {
    if (!n) return;
    if (n->maxHi < pt) return;
    queryPoint(n->left, pt, out);
    if (n->iv.lo <= pt && pt <= n->iv.hi) out.push_back(n->iv);
    if (n->iv.lo <= pt) queryPoint(n->right, pt, out);
  }

  Node *findMin(Node *n) {
    return minNode(n);
  }

  Node *removeMin(Node *&n) {
    if (!n) return nullptr;
    if (!n->left) {
      Node *del = n;
      n = n->right;
      return del;
    }
    Node *del = removeMin(n->left);
    upd(n);
    return del;
  }

  void eraseIv(Node *&n, const Interval &iv) {
    if (!n) return;
    if (cmpIv(iv, n->iv)) {
      eraseIv(n->left, iv);
    } else if (cmpIv(n->iv, iv)) {
      eraseIv(n->right, iv);
    } else {
      // Found the node to remove
      Node *del = n;
      if (!n->left) {
        n = n->right;
      } else if (!n->right) {
        n = n->left;
      } else {
        Node *succ = minNode(n->right);
        n->iv = succ->iv;
        eraseIv(n->right, succ->iv);
      }
      delete del;
      sz--;
    }
    if (n) rebuild();
  }

  void destroy(Node *n) {
    if (!n) return;
    destroy(n->left);
    destroy(n->right);
    delete n;
  }

public:
  IntervalTree() = default;
  ~IntervalTree() { destroy(root); }

  void insert(const Interval &iv) { rb(iv); }

  void erase(const Interval &iv) { eraseIv(root, iv); }

  std::vector<Interval> query(int pt) const {
    std::vector<Interval> out;
    queryPoint(root, pt, out);
    return out;
  }

  int size() const { return sz; }

  bool empty() const { return sz == 0; }
};

int main() {
  // Test empty tree
  {
    IntervalTree t;
    assert(t.empty());
    auto res = t.query(5);
    assert(res.empty());
  }

  // Test basic insert and query
  {
    IntervalTree t;
    t.insert({1, 5});
    t.insert({3, 8});
    t.insert({10, 15});
    t.insert({6, 9});
    assert(t.size() == 4);
    assert(!t.empty());

    // Point 4 overlaps [1,5] and [3,8]
    auto res = t.query(4);
    assert(res.size() == 2);

    // Point 10 overlaps [10,15] only
    res = t.query(10);
    assert(res.size() == 1);
    assert(res[0].lo == 10 && res[0].hi == 15);

    // Point 7 overlaps [3,8] and [6,9]
    res = t.query(7);
    assert(res.size() == 2);

    // Point 0 overlaps nothing
    res = t.query(0);
    assert(res.empty());
  }

  // Test touching endpoints (inclusive)
  {
    IntervalTree t;
    t.insert({1, 5});
    t.insert({5, 10});
    t.insert({10, 20});

    // Point 5 touches [1,5] and [5,10]
    auto res = t.query(5);
    assert(res.size() == 2);

    // Point 10 touches [5,10] and [10,20]
    res = t.query(10);
    assert(res.size() == 2);

    // Point 1 touches [1,5] only
    res = t.query(1);
    assert(res.size() == 1);

    // Point 20 touches [10,20] only
    res = t.query(20);
    assert(res.size() == 1);
  }

  // Test erase
  {
    IntervalTree t;
    t.insert({1, 5});
    t.insert({3, 8});
    t.insert({10, 15});
    t.insert({6, 9});

    // Erase [3,8]
    t.erase({3, 8});
    assert(t.size() == 3);

    // Point 4 now overlaps [1,5] only
    auto res = t.query(4);
    assert(res.size() == 1);
    assert(res[0].lo == 1 && res[0].hi == 5);

    // Point 7 now overlaps [6,9] only
    res = t.query(7);
    assert(res.size() == 1);
    assert(res[0].lo == 6 && res[0].hi == 9);

    // Erase [1,5]
    t.erase({1, 5});
    assert(t.size() == 2);
    res = t.query(1);
    assert(res.empty());

    // Erase remaining
    t.erase({6, 9});
    t.erase({10, 15});
    assert(t.empty());
    res = t.query(12);
    assert(res.empty());
  }

  // Test single-element tree
  {
    IntervalTree t;
    t.insert({5, 5});
    assert(t.size() == 1);
    auto res = t.query(5);
    assert(res.size() == 1);
    res = t.query(4);
    assert(res.empty());
    res = t.query(6);
    assert(res.empty());

    t.erase({5, 5});
    assert(t.empty());
  }

  // Test overlapping intervals
  {
    IntervalTree t;
    t.insert({1, 10});
    t.insert({2, 5});
    t.insert({3, 20});
    t.insert({6, 8});

    // Point 4 overlaps [1,10], [2,5], [3,20]
    auto res = t.query(4);
    assert(res.size() == 3);

    // Point 7 overlaps [1,10], [3,20], [6,8]
    res = t.query(7);
    assert(res.size() == 3);

    // Point 15 overlaps [3,20] only
    res = t.query(15);
    assert(res.size() == 1);
    assert(res[0].lo == 3 && res[0].hi == 20);
  }

  std::cout << "All tests passed!" << std::endl;
  return 0;
}
