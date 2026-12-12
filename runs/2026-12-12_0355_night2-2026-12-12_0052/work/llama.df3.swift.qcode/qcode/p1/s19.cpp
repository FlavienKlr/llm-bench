#include <algorithm>
#include <cassert>
#include <string>
#include <vector>

template <typename T>
struct Interval {
  T lo{}, hi{};
  bool valid() const { return lo <= hi; }
  bool covers(T x) const { return lo <= x && x <= hi; }
  bool overlaps(const Interval& o) const { return lo <= o.hi && o.lo <= hi; }
  bool operator<(const Interval& o) const { return lo < o.lo; }
};

template <typename T>
class IntervalTree {
  using Iv = Interval<T>;
  struct Node {
    Iv iv;
    T maxHi{};
    int l = -1, r = -1, sz = 1;
  };
  std::vector<Node> t;
  static int newNode(Iv iv) {
    t.push_back({iv, iv.hi, -1, -1, 1});
    return (int)t.size() - 1;
  }
  static void pull(int x) {
    auto& n = t[x];
    n.sz = 1; n.maxHi = n.iv.hi;
    if (n.l >= 0) { n.sz += t[n.l].sz; n.maxHi = std::max(n.maxHi, t[n.l].maxHi); }
    if (n.r >= 0) { n.sz += t[n.r].sz; n.maxHi = std::max(n.maxHi, t[n.r].maxHi); }
  }
  static int build(const std::vector<Iv>& a, int l, int r) {
    if (l > r) return -1;
    int m = (l + r) / 2;
    int x = newNode(a[m]);
    t[x].l = build(a, l, m - 1);
    t[x].r = build(a, m + 1, r);
    pull(x);
    return x;
  }
  void collect(int x, T p, std::vector<Iv>& out) const {
    if (x < 0) return;
    const auto& n = t[x];
    if (n.iv.covers(p)) out.push_back(n.iv);
    if (n.l >= 0 && t[n.l].maxHi >= p) collect(n.l, p, out);
    if (n.r >= 0) collect(n.r, p, out);
  }
  int eraseNode(int x, const Iv& target) {
    if (x < 0) return -1;
    auto& n = t[x];
    if (n.iv.lo == target.lo && n.iv.hi == target.hi) {
      int rep = -1;
      if (n.l >= 0 && n.r >= 0) {
        rep = n.r;
        while (t[rep].l >= 0) rep = t[rep].l;
        std::swap(n.iv, t[rep].iv);
      } else if (n.l >= 0) rep = n.l;
      else rep = n.r;
      t[x] = rep >= 0 ? t[rep] : Node{};
      pull(x);
      return rep;
    }
    bool goL = t[n.l].maxHi >= target.lo;
    n.l = goL ? eraseNode(n.l, target) : n.l;
    n.r = goL ? n.r : eraseNode(n.r, target);
    pull(x);
    return x;
  }

 public:
  IntervalTree() = default;
  explicit IntervalTree(std::vector<Iv> a) {
    std::sort(a.begin(), a.end());
    build(a, 0, (int)a.size() - 1);
  }
  bool empty() const { return t.empty(); }
  std::vector<Iv> query(T p) const {
    std::vector<Iv> r; collect(0, p, r); return r;
  }
  void insert(Iv iv) {
    if (!iv.valid()) return;
    int x = 0;
    while (x >= 0) {
      if (iv < t[x].iv) {
        if (t[x].l < 0) { t[x].l = newNode(iv); pull(x); return; }
        x = t[x].l;
      } else {
        t[x].maxHi = std::max(t[x].maxHi, iv.hi);
        if (t[x].r < 0) { t[x].r = newNode(iv); pull(x); return; }
        x = t[x].r;
      }
    }
  }
  bool erase(const Iv& target) {
    if (t.empty()) return false;
    std::vector<Iv> old = t;
    int res = eraseNode(0, target);
    return res >= 0 && t != old;
  }
};

int main() {
  using IT = IntervalTree<int>;

  // Build tree with sample intervals
  IT tree({{1, 5}, {3, 7}, {8, 10}, {12, 15}, {14, 20}});

  // --- Overlap queries ---
  { auto r = tree.query(4);  assert(r.size() == 2); }   // [1,5] and [3,7]
  { auto r = tree.query(6);  assert(r.size() == 1); }   // [3,7]
  { auto r = tree.query(9);  assert(r.size() == 1); }   // [8,10]
  { auto r = tree.query(15); assert(r.size() == 2); }   // [12,15] and [14,20]
  { auto r = tree.query(100); assert(r.empty()); }       // no overlap

  // --- Touching endpoints (inclusive) ---
  {
    IT t({{1, 5}, {5, 10}});
    auto r = t.query(5);
    assert(r.size() == 2);  // both intervals touch at 5
  }

  // --- Point before all / after all ---
  { auto r = tree.query(0);   assert(r.empty()); }
  { auto r = tree.query(20);  assert(r.size() == 1); } // [14,20]

  // --- Erase ---
  {
    IT t({{1, 5}, {3, 7}, {8, 10}});
    assert(t.erase(Interval<int>{3, 7}));
    auto r = t.query(4);
    assert(r.size() == 1);  // only [1,5]
  }
  // Erase nonexistent interval
  {
    IT t({{1, 5}});
    assert(!t.erase(Interval<int>{99, 100}));
  }
  // Erase all, then empty checks
  {
    IT t({{1, 5}});
    assert(t.erase(Interval<int>{1, 5}));
    assert(t.empty());
    assert(t.query(3).empty());
  }

  // --- Empty tree ---
  {
    IT t;
    assert(t.empty());
    assert(t.query(0).empty());
    assert(!t.erase(Interval<int>{1, 2}));
  }

  // --- Incremental inserts ---
  {
    IT t;
    t.insert({5, 10});
    t.insert({1, 3});
    t.insert({8, 12});
    t.insert({2, 6});
    auto r = t.query(5);
    assert(r.size() == 3);  // [1,3],[5,10],[2,6]
    auto r2 = t.query(9);
    assert(r2.size() == 2); // [5,10],[8,12]
  }

  return 0;
}
