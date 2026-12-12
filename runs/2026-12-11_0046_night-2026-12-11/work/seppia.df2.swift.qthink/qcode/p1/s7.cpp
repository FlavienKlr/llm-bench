#include <algorithm>
#include <cassert>
#include <climits>
#include <iostream>
#include <string>
#include <vector>

struct Interval {
  int lo, hi;
  std::string name;
};

// Centered interval tree: BST on (lo, hi, name); each node stores max(hi) of its subtree.
class IntervalTree {
 public:
  ~IntervalTree() { clear(); }
  bool insert(Interval iv) { return insert(root_, iv); }
  bool erase(const Interval& iv) { return erase(root_, iv); }
  int  size() const { return szOf(root_); }
  bool empty() const { return root_ == nullptr; }
  void clear() { destroy(root_); root_ = nullptr; }

  std::vector<Interval> query(int p) const {
    std::vector<Interval> out;
    collect(root_, p, out);
    return out;
  }

 private:
  struct Node {
    Interval iv;
    int mx = 0;  // max hi over subtree
    int sz = 1;
    Node *l = nullptr, *r = nullptr;
    explicit Node(const Interval& i) : iv(i), mx(i.hi) {}
  };

  static int mxOf(const Node* n) { return n ? n->mx : INT_MIN; }
  static int szOf(const Node* n) { return n ? n->sz : 0; }
  static void pull(Node* n) {
    if (!n) return;
    n->mx = std::max({n->iv.hi, mxOf(n->l), mxOf(n->r)});
    n->sz = 1 + szOf(n->l) + szOf(n->r);
  }
  static bool less(const Interval& a, const Interval& b) {
    if (a.lo != b.lo) return a.lo < b.lo;
    if (a.hi != b.hi) return a.hi < b.hi;
    return a.name < b.name;
  }
  static bool eq(const Interval& a, const Interval& b) {
    return a.lo == b.lo && a.hi == b.hi && a.name == b.name;
  }

  Node* root_ = nullptr;

  bool insert(Node*& cur, const Interval& iv) {
    if (!cur) { cur = new Node(iv); return true; }
    if (eq(cur->iv, iv)) return false;
    insert(less(iv, cur->iv) ? cur->l : cur->r, iv);
    pull(cur);
    return true;
  }

  bool erase(Node*& cur, const Interval& iv) {
    if (!cur) return false;
    if (eq(cur->iv, iv)) {
      Node* d = cur;
      if (!d->l) cur = d->r;
      else if (!d->r) cur = d->l;
      else {
        Node* s = d->r;
        while (s->l) s = s->l;              // in-order successor
        std::swap(cur->iv, s->iv);          // move successor into deleted slot
        cur = s;
        erase(cur->r, iv);                  // remove successor from right subtree
      }
      delete d;
      pull(cur);
      return true;
    }
    const bool found = erase(less(iv, cur->iv) ? cur->l : cur->r, iv);
    pull(cur);
    return found;
  }

  void collect(const Node* n, int p, std::vector<Interval>& out) const {
    if (!n) return;
    if (n->iv.lo <= p && p <= n->iv.hi) out.push_back(n->iv);
    if (mxOf(n->l) >= p) collect(n->l, p, out);   // left subtree may hold lo <= p
    if (p >= n->iv.lo) collect(n->r, p, out);     // right subtree lo >= n->lo
  }

  void destroy(Node* n) {
    if (!n) return;
    destroy(n->l);
    destroy(n->r);
    delete n;
  }
};

int main() {
  IntervalTree t;

  // Empty tree.
  assert(t.empty());
  assert(t.size() == 0);
  assert(t.query(0).empty());

  assert(t.insert({1, 4, "A"}));
  assert(t.insert({3, 8, "B"}));
  assert(t.insert({5, 5, "E"}));
  assert(t.insert({10, 12, "C"}));
  assert(t.insert({12, 20, "D"}));
  assert(!t.insert({5, 5, "E"}));  // duplicate rejected
  assert(t.size() == 5);

  // Interior point.
  {
    auto v = t.query(5);
    assert(v.size() == 2);
  }
  // Touching endpoints: p == lo and p == hi count as overlap.
  {
    auto v = t.query(4);
    assert(v.size() == 1 && v[0].name == "A");
    v = t.query(8);
    assert(v.size() == 1 && v[0].name == "B");
    v = t.query(20);
    assert(v.size() == 1 && v[0].name == "D");
    v = t.query(12);
    assert(v.size() == 2);  // C and D meet at 12
  }
  // Non-overlapping point.
  assert(t.query(9).empty());
  assert(t.query(0).empty());
  assert(t.query(21).empty());

  // Erase an existing interval changes results.
  assert(t.erase({5, 5, "E"}));
  assert(t.size() == 4);
  {
    auto v = t.query(5);
    assert(v.size() == 1 && v[0].name == "B");
  }
  // Erase a non-existent interval.
  assert(!t.erase({5, 5, "E"}));
  assert(!t.erase({99, 99, "Z"}));

  // Erase all, then verify empty behavior again.
  assert(t.erase({1, 4, "A"}));
  assert(t.erase({3, 8, "B"}));
  assert(t.erase({10, 12, "C"}));
  assert(t.erase({12, 20, "D"}));
  assert(t.empty());
  assert(t.query(5).empty());
  assert(t.insert({7, 9, "X"}));  // reuse after clearing
  auto v = t.query(9);
  assert(v.size() == 1 && v[0].name == "X");

  std::cout << "all tests passed\n";
  return 0;
}
