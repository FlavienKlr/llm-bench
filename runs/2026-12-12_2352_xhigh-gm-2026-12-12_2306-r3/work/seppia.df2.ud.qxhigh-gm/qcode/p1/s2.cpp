// Interval tree over closed integer intervals [low, high].
// Structure: randomized balanced BST (treap) keyed by (low, high), augmented with
// subtree min(low)/max(high) so point queries prune whole subtrees.
// Ops: insert, erase (removes one copy), query(p) -> all intervals covering p.

#include <algorithm>
#include <cassert>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <random>
#include <vector>

struct Interval {
  int low = 0;
  int high = -1;  // low > high: empty interval, covers nothing
};

inline bool operator==(const Interval& a, const Interval& b) {
  return a.low == b.low && a.high == b.high;
}
inline bool operator!=(const Interval& a, const Interval& b) { return !(a == b); }
inline bool operator<(const Interval& a, const Interval& b) {
  return a.low != b.low ? a.low < b.low : a.high < b.high;
}
inline bool covers(const Interval& iv, int p) { return iv.low <= p && p <= iv.high; }

class IntervalTree {
 public:
  IntervalTree() = default;
  IntervalTree(const IntervalTree&) = delete;
  IntervalTree& operator=(const IntervalTree&) = delete;
  ~IntervalTree() { destroy(root_); }

  void insert(Interval iv) { root_ = merge(root_, new Node(iv, rng_())); }

  bool erase(const Interval& iv) {  // removes a single copy of iv
    bool gone = false;
    root_ = eraseRec(root_, iv, &gone);
    return gone;
  }

  std::vector<Interval> query(int p) const {  // sorted by (low, high)
    std::vector<Interval> out;
    collect(root_, p, out);
    std::sort(out.begin(), out.end());
    return out;
  }

  bool empty() const { return root_ == nullptr; }
  std::size_t size() const { return count(root_); }

 private:
  struct Node {
    Interval iv;
    int maxHigh;
    int minLow;
    std::uint32_t pri;
    std::size_t cnt;
    Node* left = nullptr;
    Node* right = nullptr;
    Node(Interval i, std::uint32_t p)
        : iv(i), maxHigh(i.high), minLow(i.low), pri(p), cnt(1) {}
  };

  Node* root_ = nullptr;
  std::mt19937 rng_{0x9E3779B9u};

  static std::size_t count(Node* n) { return n ? n->cnt : 0; }
  static int maxHighOf(Node* n) { return n ? n->maxHigh : INT_MIN; }
  static int minLowOf(Node* n) { return n ? n->minLow : INT_MAX; }

  static void pull(Node* n) {
    n->cnt = 1 + count(n->left) + count(n->right);
    n->maxHigh = std::max(n->iv.high, std::max(maxHighOf(n->left), maxHighOf(n->right)));
    n->minLow = std::min(n->iv.low, std::min(minLowOf(n->left), minLowOf(n->right)));
  }

  static void destroy(Node* n) {
    if (!n) return;
    destroy(n->left);
    destroy(n->right);
    delete n;
  }

  static Node* merge(Node* a, Node* b) {  // every key of a sorts before every key of b
    if (!a) return b;
    if (!b) return a;
    if (b->pri > a->pri) { a->right = merge(a->right, b); pull(a); return a; }
    b->left = merge(a, b->left); pull(b); return b;
  }

  static Node* eraseRec(Node* n, const Interval& iv, bool* gone) {
    if (!n) return nullptr;
    if (n->iv == iv) {
      *gone = true;
      Node* l = n->left;
      Node* r = n->right;
      delete n;
      return merge(l, r);  // still a valid treap
    }
    if (iv < n->iv) n->left = eraseRec(n->left, iv, gone);
    else n->right = eraseRec(n->right, iv, gone);
    pull(n);
    return n;
  }

  static void collect(const Node* n, int p, std::vector<Interval>& out) {
    if (!n || n->maxHigh < p || n->minLow > p) return;  // subtree ends before p
    collect(n->left, p, out);                          // or starts after p
    if (covers(n->iv, p)) out.push_back(n->iv);
    collect(n->right, p, out);
  }
};

namespace {
std::vector<Interval> bruteForce(const std::vector<Interval>& all, int p) {
  std::vector<Interval> hit;
  for (const Interval& iv : all) if (covers(iv, p)) hit.push_back(iv);
  std::sort(hit.begin(), hit.end());
  return hit;
}
}  // namespace

int main() {
  IntervalTree t;
  assert(t.empty());
  assert(t.size() == 0);
  assert(t.query(0).empty());
  assert(t.query(-1000).empty());
  assert(!t.erase(Interval{2, 4}));  // erase on an empty tree

  const std::vector<Interval> data = {
      {1, 5}, {3, 7}, {8, 10}, {10, 12}, {0, 0},
      {-5, -1}, {2, 2}, {4, 20}, {-1, -1}, {7, 7}};
  for (const Interval& iv : data) t.insert(iv);
  assert(t.size() == data.size());

  // Point queries match a brute-force scan for every point, endpoints included.
  for (int p = -10; p <= 25; ++p) assert(t.query(p) == bruteForce(data, p));

  // Touching endpoints: a shared endpoint counts as an overlap.
  IntervalTree touch;
  touch.insert(Interval{1, 3});
  touch.insert(Interval{3, 5});
  touch.insert(Interval{5, 9});
  assert(touch.query(0).empty());
  assert(touch.query(1).size() == 1);   // low endpoint of [1,3]
  assert(touch.query(3).size() == 2);   // shared endpoint of [1,3] and [3,5]
  assert(touch.query(4).size() == 1);
  assert(touch.query(5).size() == 2);   // shared endpoint of [3,5] and [5,9]
  assert(touch.query(9).size() == 1);   // high endpoint of [5,9]
  assert(touch.query(10).empty());

  // Duplicates are kept; erase removes exactly one copy.
  IntervalTree dup;
  dup.insert(Interval{2, 4});
  dup.insert(Interval{2, 4});
  assert(dup.query(3).size() == 2);
  assert(dup.erase(Interval{2, 4}));
  assert(dup.size() == 1);
  assert(dup.query(3).size() == 1);
  assert(dup.erase(Interval{2, 4}));
  assert(dup.query(3).empty());
  assert(!dup.erase(Interval{2, 6}));  // absent interval

  // Remove the intervals one by one, re-checking every answer each time.
  for (std::size_t k = 0; k < data.size(); ++k) {
    assert(t.erase(data[k]));
    const std::vector<Interval> rest(data.begin() + k + 1, data.end());
    for (int p = -10; p <= 25; ++p) assert(t.query(p) == bruteForce(rest, p));
    assert(t.size() == data.size() - k - 1);
  }
  assert(t.empty());
  assert(t.query(0).empty());
  assert(!t.erase(data[0]));

  std::cout << "all interval-tree tests passed\n";
  return 0;
}
