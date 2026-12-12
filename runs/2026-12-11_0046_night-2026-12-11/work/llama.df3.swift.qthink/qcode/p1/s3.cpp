#include <algorithm>
#include <cassert>
#include <climits>
#include <memory>
#include <set>
#include <utility>
#include <vector>

struct Iv { int lo, hi; };

// Centered interval tree: each node stores a center value c, the intervals
// fully straddling c (in medLo/medHi), and two children splitting the rest.
class IntervalTree {
  struct Node {
    int center;
    std::multiset<std::pair<int, int>> medLo;  // straddling intervals, by lo
    std::multiset<std::pair<int, int>> medHi;  // straddling intervals, by hi
    std::unique_ptr<Node> l, r;
    explicit Node(int c) : center(c) {}
  };
  std::unique_ptr<Node> root;

  static int mid(int a, int b) { return a + (b - a) / 2; }

  static void insertRec(std::unique_ptr<Node>* np, Iv iv) {
    if (!*np) *np = std::make_unique<Node>(mid(iv.lo, iv.hi));
    Node* n = np->get();
    if (iv.hi < n->center) insertRec(&n->l, iv);
    else if (iv.lo > n->center) insertRec(&n->r, iv);
    else {
      n->medLo.insert({iv.lo, iv.hi});
      n->medHi.insert({iv.hi, iv.lo});
    }
  }

  static void queryRec(const Node* n, int p, std::vector<Iv>* out) {
    if (!n) return;
    if (p == n->center) {
      for (const auto& e : n->medLo) out->push_back({e.first, e.second});
    } else if (p < n->center) {
      for (auto it = n->medLo.upper_bound({p, INT_MAX}); it != n->medLo.begin();) {
        --it;
        out->push_back({it->first, it->second});
      }
      queryRec(n->l.get(), p, out);
    } else {
      for (auto it = n->medHi.lower_bound({p, INT_MIN}); it != n->medHi.end(); ++it)
        out->push_back({it->second, it->first});
      queryRec(n->r.get(), p, out);
    }
  }

public:
  void insert(Iv iv) {
    assert(iv.lo <= iv.hi);
    if (!root) root = std::make_unique<Node>(mid(iv.lo, iv.hi));
    insertRec(&root, iv);
  }

  bool erase(Iv iv) {
    Node* n = root.get();
    while (n) {
      if (iv.hi < n->center) n = n->l.get();
      else if (iv.lo > n->center) n = n->r.get();
      else {
        auto it = n->medLo.find(std::make_pair(iv.lo, iv.hi));
        if (it == n->medLo.end()) return false;
        n->medLo.erase(it);
        n->medHi.erase(std::make_pair(iv.hi, iv.lo));
        return true;
      }
    }
    return false;
  }

  std::vector<Iv> query(int p) const {
    std::vector<Iv> out;
    queryRec(root.get(), p, &out);
    return out;
  }

  size_t size() const { return countRec(root.get()); }

private:
  static size_t countRec(const Node* n) {
    if (!n) return 0;
    return n->medLo.size() + countRec(n->l.get()) + countRec(n->r.get());
  }
};

static int hits(const IntervalTree& t, int p) {
  return static_cast<int>(t.query(p).size());
}

int main() {
  // Empty tree.
  IntervalTree t;
  assert(t.size() == 0);
  assert(hits(t, 0) == 0);
  assert(!t.erase({1, 1}));

  t.insert({1, 5});
  t.insert({2, 3});
  t.insert({5, 7});
  t.insert({10, 12});
  t.insert({10, 11});
  assert(t.size() == 5);

  // Overlaps.
  assert(hits(t, 3) == 2);   // [1,5], [2,3]
  assert(hits(t, 4) == 1);   // [1,5]
  assert(hits(t, 6) == 1);   // [5,7]
  assert(hits(t, 10) == 2);  // [10,12], [10,11]
  assert(hits(t, 11) == 2);
  assert(hits(t, 12) == 1);  // [10,12]

  // Touching endpoints are included (closed intervals).
  assert(hits(t, 5) == 2);   // [1,5] and [5,7]
  assert(hits(t, 9) == 0);   // gap between 7 and 10
  assert(hits(t, 1) == 1);
  assert(hits(t, 7) == 1);

  // Erase.
  assert(t.erase({2, 3}));
  assert(hits(t, 3) == 1);
  assert(!t.erase({2, 3}));
  assert(!t.erase({4, 4}));
  assert(t.size() == 4);
  assert(t.erase({10, 11}));
  assert(hits(t, 11) == 1);

  // Point intervals and erasing everything.
  t.insert({3, 3});
  assert(hits(t, 3) == 2);   // [1,5] and [3,3]
  assert(hits(t, 2) == 1);
  assert(t.erase({3, 3}));
  assert(hits(t, 3) == 1);
  t.erase({1, 5});
  t.erase({5, 7});
  t.erase({10, 12});
  assert(t.size() == 0);
  assert(hits(t, 3) == 0);

  return 0;
}
