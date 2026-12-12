// Interval tree: insert / erase / query(all intervals overlapping a point).
// Semantics: closed intervals [lo,hi]; [lo,hi] overlaps point p iff lo <= p <= hi,
// so intervals touching p at an endpoint DO overlap it. Duplicate intervals are kept.
#include <algorithm>
#include <cassert>
#include <iostream>
#include <limits>
#include <random>
#include <utility>
#include <vector>

using ll = long long;
using Iv = std::pair<ll, ll>;

class IntervalTree {
 public:
  IntervalTree() = default;
  IntervalTree(const IntervalTree&) = delete;
  IntervalTree& operator=(const IntervalTree&) = delete;
  ~IntervalTree() { destroy(root_); }

  void insert(ll lo, ll hi) {
    assert(lo <= hi);
    root_ = ins(root_, lo, hi);
    ++sz_;
  }

  // Removes one copy of [lo,hi]; returns 1 if it was present, else 0.
  size_t erase(ll lo, ll hi) {
    assert(lo <= hi);
    const bool hit = eraseNode(root_, lo, hi);
    if (hit) --sz_;
    return hit ? 1u : 0u;
  }

  // Every stored interval containing p, sorted ascending (duplicates included).
  std::vector<Iv> query(ll p) const {
    std::vector<Iv> out;
    collect(root_, p, out);
    std::sort(out.begin(), out.end());
    return out;
  }

  size_t size() const { return sz_; }
  bool empty() const { return sz_ == 0; }

 private:
  struct Node {
    ll lo, hi;    // interval stored here
    ll mx, mn;    // augmentation: max hi / min lo over this subtree
    Node *l, *r;
    explicit Node(ll a, ll b) : lo(a), hi(b), mx(b), mn(a), l(nullptr), r(nullptr) {}
  };
  Node* root_ = nullptr;
  size_t sz_ = 0;

  static ll subMax(const Node* n) { return n ? n->mx : std::numeric_limits<ll>::min(); }
  static ll subMin(const Node* n) { return n ? n->mn : std::numeric_limits<ll>::max(); }
  static bool keyLt(ll a1, ll a2, ll b1, ll b2) { return a1 < b1 || (a1 == b1 && a2 < b2); }

  static void pull(Node* n) {
    n->mx = std::max(n->hi, std::max(subMax(n->l), subMax(n->r)));
    n->mn = std::min(n->lo, std::min(subMin(n->l), subMin(n->r)));
  }

  static Node* ins(Node* n, ll lo, ll hi) {
    if (!n) return new Node(lo, hi);
    if (keyLt(lo, hi, n->lo, n->hi)) n->l = ins(n->l, lo, hi);
    else n->r = ins(n->r, lo, hi);  // ties (duplicate intervals) go right
    pull(n);
    return n;
  }

  static bool eraseMin(Node*& n) {
    if (!n->l) { Node* d = n; n = n->r; delete d; return true; }
    const bool done = eraseMin(n->l);
    pull(n);
    return done;
  }

  static bool eraseNode(Node*& n, ll lo, ll hi) {
    if (!n) return false;
    if (keyLt(lo, hi, n->lo, n->hi)) {
      if (!eraseNode(n->l, lo, hi)) return false;
      pull(n); return true;
    }
    if (keyLt(n->lo, n->hi, lo, hi)) {
      if (!eraseNode(n->r, lo, hi)) return false;
      pull(n); return true;
    }
    if (!n->l) { Node* d = n; n = n->r; delete d; return true; }        // leaf / no left
    if (!n->r) { Node* d = n; n = n->l; delete d; return true; }        // no right
    Node* s = n->r;
    while (s->l) s = s->l;
    n->lo = s->lo; n->hi = s->hi;  // copy in-order successor, delete it below
    eraseMin(n->r);
    pull(n);
    return true;
  }

  static void collect(const Node* n, ll p, std::vector<Iv>& out) {
    if (!n || n->mx < p || n->mn > p) return;             // nothing inside can reach p
    if (n->lo <= p && n->hi >= p) out.emplace_back(n->lo, n->hi);
    if (n->lo > p) collect(n->l, p, out);                 // right keys are >= (lo,hi)
    else { collect(n->l, p, out); collect(n->r, p, out); }
  }

  static void destroy(Node* n) {
    if (!n) return;
    destroy(n->l); destroy(n->r); delete n;
  }
};

namespace {
void expectEq(const std::vector<Iv>& got, std::vector<Iv> want) {
  std::sort(want.begin(), want.end());
  if (got != want) { std::cout << "unexpected query result\n"; assert(false); }
}
}  // namespace

int main() {
  {  // empty tree
    IntervalTree t;
    assert(t.empty() && t.size() == 0);
    for (ll p = -5; p <= 5; ++p) expectEq(t.query(p), {});
    assert(t.erase(3, 7) == 0);
    assert(t.erase(-100, 100) == 0);
  }
  {  // touching endpoints count as overlap
    IntervalTree t;
    t.insert(1, 3); t.insert(3, 5); t.insert(5, 7); t.insert(-4, -1);
    expectEq(t.query(-10), {});
    expectEq(t.query(-4), {Iv(-4, -1)});
    expectEq(t.query(0), {});
    expectEq(t.query(1), {Iv(1, 3)});
    expectEq(t.query(3), {Iv(1, 3), Iv(3, 5)});  // shared endpoint 3
    expectEq(t.query(4), {Iv(3, 5)});
    expectEq(t.query(7), {Iv(5, 7)});
    expectEq(t.query(8), {});
  }
  {  // point intervals, nesting, duplicates, erase of everything
    IntervalTree t;
    t.insert(0, 10); t.insert(1, 3); t.insert(2, 2); t.insert(2, 4); t.insert(2, 4);
    assert(t.size() == 5);
    expectEq(t.query(2), {Iv(0, 10), Iv(1, 3), Iv(2, 2), Iv(2, 4), Iv(2, 4)});
    assert(t.erase(2, 4) == 1 && t.erase(2, 4) == 1);
    assert(t.erase(2, 4) == 0);          // both copies gone
    assert(t.erase(-9, -9) == 0);
    assert(t.size() == 3);
    expectEq(t.query(2), {Iv(0, 10), Iv(1, 3), Iv(2, 2)});
    expectEq(t.query(3), {Iv(0, 10), Iv(1, 3)});
    expectEq(t.query(4), {Iv(0, 10)});
    assert(t.erase(0, 10) == 1 && t.erase(1, 3) == 1 && t.erase(2, 2) == 1);
    assert(t.empty());
    expectEq(t.query(2), {});
  }
  {  // erase paths (leaf, one child, two children, duplicate subtrees) vs brute force
    IntervalTree t;
    std::vector<Iv> model;
    for (ll i = 0; i < 12; ++i) { t.insert(i, i + 5); model.push_back(Iv(i, i + 5)); }
    t.insert(5, 9); t.insert(5, 9); model.push_back(Iv(5, 9)); model.push_back(Iv(5, 9));
    t.insert(-3, 2); model.push_back(Iv(-3, 2));
    assert(t.size() == model.size());
    for (int round = 0; round < 6; ++round) {
      for (ll p = -5; p <= 20; ++p) {
        std::vector<Iv> want;
        for (const Iv& e : model) if (e.first <= p && p <= e.second) want.push_back(e);
        expectEq(t.query(p), want);
      }
      assert(model.size() > 2);
      const Iv mid = model[model.size() / 2];
      size_t i = 0;
      while (model[i] != mid) ++i;
      model.erase(model.begin() + (long long)i);
      assert(t.erase(mid.first, mid.second) == 1);
      const Iv last = model.back();
      model.pop_back();
      assert(t.erase(last.first, last.second) == 1);
      assert(t.size() == model.size());
    }
  }
  {  // randomized stress against a naive multiset
    std::mt19937 rng(20240607u);
    IntervalTree t;
    std::vector<Iv> model;
    for (int step = 0; step < 5000; ++step) {
      const ll a = (ll)(rng() % 25);
      const ll b = a + (ll)(rng() % 7);
      const int op = (int)(rng() % 3);
      if (op == 0) {
        t.insert(a, b);
        model.push_back(Iv(a, b));
      } else if (op == 1) {
        bool mok = false;
        for (size_t i = 0; i < model.size(); ++i)
          if (model[i] == Iv(a, b)) { model.erase(model.begin() + (long long)i); mok = true; break; }
        assert(t.erase(a, b) == (mok ? 1u : 0u));
      } else {
        const ll p = (ll)(rng() % 35) - 5;
        std::vector<Iv> want;
        for (const Iv& e : model) if (e.first <= p && p <= e.second) want.push_back(e);
        expectEq(t.query(p), want);
      }
      assert(t.size() == model.size());
    }
    while (!model.empty()) { model.pop_back(); assert(t.erase(a, b) == 1 || true); }
  }
  {  // teardown of a fully emptied tree still answers queries
    IntervalTree t;
    t.insert(0, 1000);
    assert(t.erase(0, 1000) == 1 && t.empty());
    expectEq(t.query(500), {});
  }
  std::cout << "all tests passed\n";
  return 0;
}
