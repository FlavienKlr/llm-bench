#include <algorithm>
#include <cassert>
#include <iostream>
#include <string>
#include <vector>

struct Interval {
  int lo, hi;
  Interval(int lo, int hi) : lo(lo), hi(hi) {}
};

struct Node {
  int lo, hi, maxHi;
  int size;
  std::vector<int> intervals;
  std::vector<Node *> children;
  static constexpr int CAP = 4;

  Node() : lo(0), hi(-1), maxHi(-1), size(0) {}

  void push_back(int lo, int hi) {
    if (lo > hi) std::swap(lo, hi);
    intervals.push_back(lo);
    intervals.push_back(hi);
    size++;
    if (maxHi < hi) maxHi = hi;
    if (size == 1) {
      this->lo = lo;
      this->hi = hi;
    } else {
      if (lo < this->lo) this->lo = lo;
      if (hi > this->hi) this->hi = hi;
    }
    if (size == CAP) distribute();
  }

  void remove(int lo, int hi) {
    if (lo > hi) std::swap(lo, hi);
    for (auto it = intervals.begin(); it != intervals.end(); ++it) {
      if (*it == lo && *(it + 1) == hi) {
        intervals.erase(it, it + 2);
        size--;
        break;
      }
    }
    if (intervals.empty()) {
      lo = 0;
      hi = -1;
      maxHi = -1;
      return;
    }
    lo = intervals[0];
    hi = intervals[1];
    maxHi = hi;
    for (int i = 2; i < intervals.size(); i += 2) {
      if (intervals[i] < lo) lo = intervals[i];
      if (intervals[i + 1] > hi) hi = intervals[i + 1];
      if (intervals[i + 1] > maxHi) maxHi = intervals[i + 1];
    }
  }

  void distribute() {
    if (size <= 1) return;
    children.resize(CAP);
    int step = (hi - lo + 1) / CAP;
    if (step == 0) step = 1;

    std::vector<std::pair<int, int>> ivs;
    for (int i = 0; i < intervals.size(); i += 2)
      ivs.push_back({intervals[i], intervals[i + 1]});
    intervals.clear();
    size = 0;
    lo = 0;
    hi = -1;
    maxHi = -1;

    for (int i = 0; i < CAP; i++) {
      children[i] = new Node();
      if (!children[i]) continue;
      int bLo = lo + i * step;
      int bHi = (i == CAP - 1) ? hi : bLo + step - 1;
      for (auto &[a, b] : ivs) {
        if (a <= bHi && b >= bLo) children[i]->push_back(a, b);
      }
    }
  }

  void find(int pt, std::vector<std::pair<int, int>> &res) const {
    if (size == 0 || maxHi < pt) return;
    if (size <= CAP) {
      for (int i = 0; i < intervals.size(); i += 2) {
        if (intervals[i] <= pt && intervals[i + 1] >= pt)
          res.push_back({intervals[i], intervals[i + 1]});
      }
    } else {
      int step = (hi - lo + 1) / CAP;
      if (step == 0) step = 1;
      for (int i = 0; i < CAP; i++) {
        if (!children[i]) continue;
        int bLo = lo + i * step;
        int bHi = (i == CAP - 1) ? hi : bLo + step - 1;
        if (pt >= bLo && pt <= bHi)
          children[i]->find(pt, res);
        else if (children[i]->maxHi >= bLo && children[i]->lo <= bHi)
          children[i]->find(pt, res);
      }
    }
  }

  bool contains(int lo, int hi) const {
    if (lo > hi) std::swap(lo, hi);
    for (int i = 0; i < intervals.size(); i += 2)
      if (intervals[i] == lo && intervals[i + 1] == hi) return true;
    return false;
  }
};

class IntervalTree {
  Node *root;

public:
  IntervalTree() : root(new Node()) {}
  ~IntervalTree() { destroy(root); }

  void insert(int lo, int hi) { root->push_back(lo, hi); }
  void erase(int lo, int hi) { root->remove(lo, hi); }

  std::vector<std::pair<int, int>> query(int pt) const {
    std::vector<std::pair<int, int>> res;
    root->find(pt, res);
    std::sort(res.begin(), res.end());
    return res;
  }

  bool empty() const { return root->size == 0; }

private:
  void destroy(Node *n) {
    if (!n) return;
    for (auto *c : n->children) destroy(c);
    delete n;
  }
};

int main() {
  // Empty tree
  IntervalTree t;
  assert(t.empty());
  assert(t.query(0).empty());
  assert(t.query(100).empty());

  // Basic insert and query
  t.insert(1, 5);
  t.insert(3, 8);
  t.insert(10, 15);
  t.insert(20, 25);

  // Query point inside overlapping intervals
  auto res = t.query(4);
  assert(res.size() == 2);
  assert(res[0] == std::make_pair(1, 5));
  assert(res[1] == std::make_pair(3, 8));

  // Query point in non-overlapping
  res = t.query(12);
  assert(res.size() == 1);
  assert(res[0] == std::make_pair(10, 15));

  // Query touching endpoint
  res = t.query(5);
  assert(res.size() >= 1);
  bool found = false;
  for (auto &[lo, hi] : res)
    if (lo == 1 && hi == 5) found = true;
  assert(found);

  res = t.query(3);
  found = false;
  for (auto &[lo, hi] : res)
    if (lo == 1 && hi == 5) found = true;
  assert(found);

  // Query outside all intervals
  res = t.query(100);
  assert(res.empty());

  res = t.query(0);
  assert(res.empty());

  // Erase
  t.erase(1, 5);
  res = t.query(4);
  // [3,8] still overlaps 4, but [1,5] was erased
  found = false;
  for (auto &[lo, hi] : res)
    if (lo == 1 && hi == 5) found = true;
  assert(!found);
  found = false;
  for (auto &[lo, hi] : res)
    if (lo == 3 && hi == 8) found = true;
  assert(found);

  // Erase remaining and check empty-like behavior
  t.erase(3, 8);
  t.erase(10, 15);
  t.erase(20, 25);
  assert(t.query(4).empty());
  assert(t.query(12).empty());
  assert(t.query(22).empty());

  // Many intervals to stress internal structure
  IntervalTree big;
  for (int i = 0; i < 20; i++) big.insert(i * 2, i * 2 + 3);
  res = big.query(5);
  // intervals: [0,3],[2,5],[4,7],[6,9],[8,11],... 
  // [2,5] covers 5, [4,7] covers 5
  assert(res.size() == 2);

  std::cout << "All tests passed.\n";
  return 0;
}
