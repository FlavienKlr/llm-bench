// Centered ("median") interval tree: insert, erase, query all intervals covering a point.
// C++17.  Build & run:  g++ -std=c++17 -Wall -O2 interval_tree.cpp && ./a.out
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <iostream>
#include <memory>
#include <vector>

struct Interval {
    int low = 0, high = 0;
    bool operator<(const Interval& o) const { return low != o.low ? low < o.low : high < o.high; }
    bool operator==(const Interval& o) const { return low == o.low && high == o.high; }
};

static bool covers(const Interval& iv, int p) { return iv.low <= p && p <= iv.high; }

class IntervalTree {
  public:
    void insert(int low, int high) {                     // O(log n) expected
        assert(low <= high);
        ++size_;
        root_ = insertRec(std::move(root_), Interval{low, high});
    }
    bool erase(int low, int high) {                      // removes one stored copy
        if (!eraseRec(root_, low, high)) return false;
        --size_;
        return true;
    }
    bool contains(int low, int high) const { return search(root_.get(), low, high) != nullptr; }
    void query(int p, std::vector<Interval>& out) const { collect(root_.get(), p, out); }
    bool empty() const { return size_ == 0; }
    std::size_t size() const { return size_; }

  private:
    struct Node {
        std::vector<Interval> ivs;  // sorted by (low,high); every entry covers center
        int center = 0;
        std::unique_ptr<Node> left, right;
    };
    std::unique_ptr<Node> root_;
    std::size_t size_ = 0;

    static std::unique_ptr<Node> build(std::vector<Interval> items) {
        if (items.empty()) return nullptr;
        auto node = std::make_unique<Node>();
        std::vector<int> pts;
        pts.reserve(items.size() * 2);
        for (const auto& iv : items) { pts.push_back(iv.low); pts.push_back(iv.high); }
        std::nth_element(pts.begin(), pts.begin() + pts.size() / 2, pts.end());
        const int center = node->center = pts[pts.size() / 2];
        std::vector<Interval> lo, hi;
        for (const auto& iv : items) {
            if (covers(iv, center)) node->ivs.push_back(iv);
            else if (iv.high < center) lo.push_back(iv);   // both endpoints < center
            else hi.push_back(iv);                         // both endpoints > center
        }
        std::sort(node->ivs.begin(), node->ivs.end());
        node->left = build(std::move(lo));
        node->right = build(std::move(hi));
        return node;
    }

    static std::unique_ptr<Node> insertRec(std::unique_ptr<Node> node, const Interval& iv) {
        if (!node) return build({iv});
        if (covers(iv, node->center))
            node->ivs.insert(std::lower_bound(node->ivs.begin(), node->ivs.end(), iv), iv);
        else if (iv.high < node->center) node->left = insertRec(std::move(node->left), iv);
        else node->right = insertRec(std::move(node->right), iv);
        return node;
    }

    static bool eraseRec(std::unique_ptr<Node>& node, int low, int high) {
        if (!node) return false;
        const Interval key{low, high};
        auto it = std::lower_bound(node->ivs.begin(), node->ivs.end(), key);
        if (it != node->ivs.end() && *it == key) { node->ivs.erase(it); return true; }
        const bool changed = high < node->center ? eraseRec(node->left, low, high)
                                                 : eraseRec(node->right, low, high);
        if (changed) {                                   // rebuild the touched subtree
            std::vector<Interval> all;
            gather(node.get(), all);
            node = build(std::move(all));
        }
        return changed;
    }

    static void gather(const Node* node, std::vector<Interval>& out) {
        if (!node) return;
        out.insert(out.end(), node->ivs.begin(), node->ivs.end());
        gather(node->left.get(), out);
        gather(node->right.get(), out);
    }

    static const Node* search(const Node* node, int low, int high) {
        while (node) {
            const Interval key{low, high};
            auto it = std::lower_bound(node->ivs.begin(), node->ivs.end(), key);
            if (it != node->ivs.end() && *it == key) return node;
            node = (high < node->center) ? node->left.get() : node->right.get();
        }
        return nullptr;
    }

    static void collect(const Node* node, int p, std::vector<Interval>& out) {
        if (!node) return;
        for (const auto& iv : node->ivs) if (covers(iv, p)) out.push_back(iv);
        if (p <= node->center) collect(node->left.get(), p, out);
        else collect(node->right.get(), p, out);
    }
};

int main() {
    using V = std::vector<Interval>;
    IntervalTree t;

    // ---- empty tree ----
    assert(t.empty() && t.size() == 0);
    V r;
    t.query(-3, r);
    assert(r.empty());
    assert(!t.contains(1, 5) && !t.erase(1, 5) && t.empty());

    // ---- overlaps and touching endpoints ----
    const V seed{{10, 20}, {1, 5}, {5, 9}, {20, 30}, {-4, -1}, {7, 7}};
    for (const auto& iv : seed) t.insert(iv.low, iv.high);
    assert(t.size() == seed.size());
    for (const auto& iv : seed) assert(t.contains(iv.low, iv.high));

    auto at = [&](int p) { V v; t.query(p, v); std::sort(v.begin(), v.end()); return v; };
    assert(at(-5).empty());
    assert(at(-4) == V{{-4, -1}});          // query on a left endpoint
    assert(at(-1) == V{{-4, -1}});          // query on a right endpoint
    assert(at(0).empty());                  // gap between intervals
    assert(at(2) == V{{1, 5}});             // strict overlap
    assert(at(5) == V{{1, 5}, {5, 9}});     // two intervals end/start at the query point
    assert(at(7) == V{{5, 9}, {7, 7}});     // degenerate point interval
    assert(at(20) == V{{10, 20}, {20, 30}});
    assert(at(31).empty() && at(100).empty());

    // ---- erase ----
    assert(t.erase(5, 9));
    assert(!t.contains(5, 9) && t.size() == seed.size() - 1);
    assert(at(5) == V{{1, 5}} && at(7) == V{{7, 7}});
    assert(!t.erase(5, 9));                 // already removed
    assert(t.erase(10, 20) && t.erase(-4, -1));
    assert(at(5) == V{{1, 5}} && at(20) == V{{20, 30}} && at(-4).empty());
    assert(!t.erase(123, 456));
    assert(t.size() == 3);

    // ---- bulk check against a brute-force reference ----
    IntervalTree big;
    V naive;
    unsigned s = 12345u;
    auto rnd = [&] { s = s * 1664525u + 1013904223u; return (s >> 8) % 1000u; };
    for (int i = 0; i < 500; ++i) {
        const int a = static_cast<int>(rnd() % 80) - 30;
        const int b = a + static_cast<int>(rnd() % 20);
        big.insert(a, b);
        naive.push_back({a, b});
    }
    assert(big.size() == naive.size() && naive.size() == 500);

    auto check = [&](const IntervalTree& tr, const V& ref) {
        for (int p = -35; p <= 75; ++p) {
            V got, want;
            tr.query(p, got);
            for (const auto& iv : ref) if (covers(iv, p)) want.push_back(iv);
            std::sort(got.begin(), got.end());
            std::sort(want.begin(), want.end());
            assert(got == want);
        }
    };
    check(big, naive);

    for (std::size_t i = 0; i < naive.size(); i += 2) {   // erase nodes deep inside the tree
        const Interval iv = naive[i];
        assert(big.erase(iv.low, iv.high));
        naive.erase(std::find(naive.begin(), naive.end(), iv));
    }
    assert(big.size() == naive.size());
    check(big, naive);

    for (const auto& iv : naive) assert(big.erase(iv.low, iv.high));
    assert(big.empty() && big.size() == 0 && !big.erase(0, 0));
    check(big, naive);

    std::cout << "all tests passed\n";
}
