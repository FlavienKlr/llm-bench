#include <algorithm>
#include <cassert>
#include <climits>
#include <cstddef>
#include <memory>
#include <utility>
#include <vector>

// Centered interval tree node: every interval in `left` has lo <= lo_ ,
// every interval in `right` has lo > lo_ , and maxhi is an upper bound of
// all right endpoints in this subtree.
struct Node {
  int lo, hi, maxhi;
  std::unique_ptr<Node> left, right;
  explicit Node(int l, int h) : lo(l), hi(h), maxhi(h) {}
};

static int subtree_max(const std::unique_ptr<Node>& n) {
  return n ? n->maxhi : INT_MIN;
}

static std::unique_ptr<Node> insert_node(std::unique_ptr<Node> n, int lo, int hi) {
  if (!n) return std::make_unique<Node>(lo, hi);
  if (lo <= n->lo) {  // the smaller left endpoint must live on top
    std::swap(lo, n->lo);
    std::swap(hi, n->hi);
    n->left = insert_node(std::move(n->left), lo, hi);
  } else {
    n->right = insert_node(std::move(n->right), lo, hi);
  }
  n->maxhi = std::max(n->hi, std::max(subtree_max(n->left), subtree_max(n->right)));
  return n;
}

static void query_rec(const Node* n, int p, std::vector<std::pair<int, int>>& out) {
  while (n) {
    if (n->maxhi < p) return;  // no right endpoint >= p in this subtree
    if (n->lo <= p && p <= n->hi) out.push_back({n->lo, n->hi});
    n = (p <= n->lo) ? n->left.get() : n->right.get();
  }
}

static void collect(const Node* n, std::vector<std::pair<int, int>>& out) {
  if (!n) return;
  collect(n->left.get(), out);
  collect(n->right.get(), out);
  out.push_back({n->lo, n->hi});
}

static std::unique_ptr<Node> erase_rec(std::unique_ptr<Node> n, int lo, int hi, bool& removed) {
  if (!n) return nullptr;
  if (!removed && n->lo == lo && n->hi == hi) {  // cut node out, rebuild its subtree
    std::vector<std::pair<int, int>> rest;
    collect(n->left.get(), rest);
    collect(n->right.get(), rest);
    removed = true;
    std::unique_ptr<Node> fresh;
    for (const auto& iv : rest) fresh = insert_node(std::move(fresh), iv.first, iv.second);
    return std::move(fresh);
  }
  if (lo <= n->lo) n->left = erase_rec(std::move(n->left), lo, hi, removed);
  else             n->right = erase_rec(std::move(n->right), lo, hi, removed);
  n->maxhi = std::max(n->hi, std::max(subtree_max(n->left), subtree_max(n->right)));
  return std::move(n);
}

class IntervalTree {
 public:
  void insert(int lo, int hi) {
    assert(lo <= hi);
    root_ = insert_node(std::move(root_), lo, hi);
    ++count_;
  }
  bool erase(int lo, int hi) {  // removes one copy if present
    if (count_ == 0) return false;
    bool removed = false;
    root_ = erase_rec(std::move(root_), lo, hi, removed);
    if (removed) --count_;
    return removed;
  }
  std::vector<std::pair<int, int>> query(int p) const {  // overlaps with point p
    std::vector<std::pair<int, int>> out;
    query_rec(root_.get(), p, out);
    std::sort(out.begin(), out.end());
    return out;
  }
  bool empty() const { return count_ == 0; }
  std::size_t size() const { return count_; }

 private:
  std::unique_ptr<Node> root_;
  std::size_t count_ = 0;
};

int main() {
  // --- empty tree ---
  IntervalTree t;
  assert(t.empty() && t.size() == 0);
  assert(t.query(0).empty());
  assert(!t.erase(1, 5));

  // --- overlaps and touching endpoints ---
  t.insert(5, 10);
  t.insert(1, 3);
  t.insert(6, 6);
  t.insert(12, 20);
  t.insert(3, 5);  // touches (1,3) at 3 and (5,10) at 5
  assert(t.size() == 5);
  assert(t.query(-1).empty());
  assert((t.query(1)  == std::vector<std::pair<int,int>>{{1, 3}}));
  assert((t.query(3)  == std::vector<std::pair<int,int>>{{1, 3}, {3, 5}}));
  assert((t.query(5)  == std::vector<std::pair<int,int>>{{3, 5}, {5, 10}}));
  assert((t.query(4)  == std::vector<std::pair<int,int>>{{3, 5}}));
  assert((t.query(6)  == std::vector<std::pair<int,int>>{{5, 10}, {6, 6}}));
  assert((t.query(10) == std::vector<std::pair<int,int>>{{5, 10}}));
  assert(t.query(11).empty());
  assert((t.query(12) == std::vector<std::pair<int,int>>{{12, 20}}));
  assert((t.query(20) == std::vector<std::pair<int,int>>{{12, 20}}));
  assert(t.query(21).empty());

  // --- erase ---
  assert(t.erase(6, 6));
  assert(t.size() == 4);
  assert(!t.erase(6, 6));
  assert(t.erase(1, 3));
  assert(t.query(3) == std::vector<std::pair<int,int>>{{3, 5}});
  assert(t.erase(3, 5) && t.erase(5, 10) && t.erase(12, 20));
  assert(t.empty() && t.size() == 0 && t.query(5).empty());
  assert(!t.erase(5, 10));

  // --- duplicates ---
  IntervalTree d;
  d.insert(2, 4);
  d.insert(2, 4);
  assert(d.query(3).size() == 2);
  assert(d.erase(2, 4) && d.query(3).size() == 1);

  // --- randomized cross-check against brute force ---
  unsigned s = 12345u;
  auto rnd = [&] { s = s * 1664525u + 1013904223u; return s >> 8; };
  IntervalTree r;
  std::vector<std::pair<int, int>> model;
  for (int i = 0; i < 400; ++i) {
    int lo = static_cast<int>(rnd() % 40);
    model.emplace_back(lo, lo + static_cast<int>(rnd() % 10));
    r.insert(model.back().first, model.back().second);
  }
  assert(r.size() == model.size());
  auto check = [&] {
    for (int p = -2; p <= 55; ++p) {
      std::vector<std::pair<int, int>> brute;
      for (const auto& iv : model)
        if (iv.first <= p && p <= iv.second) brute.push_back(iv);
      std::sort(brute.begin(), brute.end());
      assert(r.query(p) == brute);
    }
  };
  check();
  std::vector<std::pair<int, int>> keep;
  for (std::size_t i = 0; i < model.size(); ++i) {
    if (i % 2 == 0) assert(r.erase(model[i].first, model[i].second));
    else keep.push_back(model[i]);
  }
  assert(!r.erase(1000, 1001));
  model.swap(keep);
  assert(r.size() == model.size());
  check();
  for (const auto& iv : model) assert(r.erase(iv.first, iv.second));
  assert(r.empty() && r.query(20).empty());
  assert(!r.erase(model.empty() ? 0 : model[0].first, 0));
  return 0;
}
