#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>

struct Node {
  int lo, hi, maxHi;
  Node *left, *right;
  Node(int l, int h)
      : lo(l), hi(h), maxHi(h), left(nullptr), right(nullptr) {}
};

Node *insert(Node *t, int lo, int hi) {
  if (!t) return new Node(lo, hi);
  if (lo <= t->lo) {
    t->right = std::move(insert(t->right, lo, hi));
  } else {
    t->left = std::move(insert(t->left, lo, hi));
  }
  t->maxHi = std::max({t->maxHi, t->hi,
                       t->left ? t->left->maxHi : INT32_MIN,
                       t->right ? t->right->maxHi : INT32_MIN});
  return t;
}

Node *findMin(Node *t) {
  while (t->left) t = t->left;
  return t;
}

void eraseNode(Node *&t) {
  if (!t->left) {
    Node *r = t->right;
    delete t;
    t = r;
  } else {
    t->left = std::move([](Node *n) -> Node * {
      Node *m = findMin(n->right);
      n->lo = m->lo;
      n->hi = m->hi;
      return n;
    }(t),
                        insert(t->right, findMin(t->right)->lo,
                               findMin(t->right)->hi)));
    // simplified: use swap-based approach below
  }
}

// Cleaner erase: find node by (lo,hi), replace with min of successor
Node *erase(Node *t, int lo, int hi) {
  if (!t) return nullptr;
  if (t->lo == lo && t->hi == hi) {
    if (!t->left) {
      Node *r = t->right;
      delete t;
      return r;
    }
    if (!t->right) {
      Node *l = t->left;
      delete t;
      return l;
    }
    Node *succ = findMin(t->right);
    t->lo = succ->lo;
    t->hi = succ->hi;
    t->right = [&]() -> Node * {
      // manual erase of min from right subtree
      Node *cur = t->right;
      Node *parent = t;
      while (cur->left) {
        parent = cur;
        cur = cur->left;
      }
      Node *rc = cur->right;
      if (parent == t) {
        parent->right = rc;
      } else {
        parent->left = rc;
      }
      delete cur;
      return rc;
    }();
  } else if (lo <= t->lo) {
    t->left = erase(t->left, lo, hi);
  } else {
    t->right = erase(t->right, lo, hi);
  }
  if (!t) return nullptr;
  t->maxHi = std::max({t->hi,
                       t->left ? t->left->maxHi : INT32_MIN,
                       t->right ? t->right->maxHi : INT32_MIN});
  return t;
}

void query(const Node *t, int pt, std::vector<std::pair<int, int>> &out) {
  if (!t || t->maxHi < pt) return;
  if (t->left) query(t->left, pt, out);
  if (t->lo <= pt && pt <= t->hi) out.emplace_back(t->lo, t->hi);
  // Check if right subtree could contain overlapping intervals
  // Right subtree has lo > t->lo, we need lo <= pt
  if (t->right && t->right->lo <= pt) query(t->right, pt, out);
}

std::vector<std::pair<int, int>> query(Node *t, int pt) {
  std::vector<std::pair<int, int>> res;
  query(t, pt, res);
  return res;
}

void freeTree(Node *t) {
  if (!t) return;
  freeTree(t->left);
  freeTree(t->right);
  delete t;
}

int main() {
  Node *root = nullptr;

  // Empty tree: query returns nothing
  assert(query(root, 5).empty());
  root = erase(root, 1, 10); // erase on empty is safe
  assert(root == nullptr);

  // Insert some intervals
  root = insert(root, 10, 20);
  root = insert(root, 5, 15);
  root = insert(root, 17, 25);
  root = insert(root, 30, 40);
  root = insert(root, 0, 1);

  // Overlap queries
  auto r = query(root, 12); // 10-20, 5-15
  assert(r.size() == 2);

  r = query(root, 20); // 10-20, 17-25 (touching endpoint)
  assert(r.size() == 2);

  r = query(root, 25); // 17-25 (endpoint)
  assert(r.size() == 1);

  r = query(root, 0); // 0-1
  assert(r.size() == 1);

  r = query(root, 1); // 0-1 (endpoint), 5-15? no (5>1)
  assert(r.size() == 1);

  r = query(root, 5); // 5-15
  assert(r.size() == 1);

  r = query(root, 10); // 10-20, 5-15 (endpoint)
  assert(r.size() == 2);

  r = query(root, 35); // 30-40
  assert(r.size() == 1);

  r = query(root, 2); // no overlap
  assert(r.empty());

  r = query(root, 100); // no overlap
  assert(r.empty());

  // Erase an interval
  root = erase(root, 5, 15);
  r = query(root, 12); // 10-20 only (5-15 removed)
  assert(r.size() == 1);

  r = query(root, 5); // no overlap now (5-15 erased, 10-20 starts at 10)
  assert(r.empty());

  // Erase non-existent interval is safe
  root = erase(root, 99, 100);
  r = query(root, 12);
  assert(r.size() == 1);

  // Erase all
  root = erase(root, 10, 20);
  root = erase(root, 17, 25);
  root = erase(root, 30, 40);
  root = erase(root, 0, 1);
  assert(root == nullptr);
  assert(query(root, 0).empty());

  std::cout << "All tests passed.\n";
  return 0;
}
