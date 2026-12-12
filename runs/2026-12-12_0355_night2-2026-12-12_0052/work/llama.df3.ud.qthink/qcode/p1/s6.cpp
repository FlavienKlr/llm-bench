#include <algorithm>
#include <cassert>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

// A classic centered interval tree: each node stores the interval with the
// largest center in its subtree and an interval that contains the center.
class IntervalTree {
public:
    struct Interval {
        int lo, hi;
    };

    void insert(int lo, int hi) {
        assert(lo <= hi);
        root_ = insertRec(std::move(root_), Interval{lo, hi});
    }

    // Removes all copies of [lo, hi] if present. Returns number removed.
    int erase(int lo, int hi) {
        int removed = eraseRec(root_, lo, hi);
        if (removed > 0) root_ = rebuild(root_);
        return removed;
    }

    // Returns all stored intervals overlapping the point p (inclusive).
    std::vector<Interval> queryPoint(int p) const {
        std::vector<Interval> out;
        queryPointRec(root_.get(), p, out);
        return out;
    }

    // Returns all stored intervals overlapping the closed range [lo, hi].
    std::vector<Interval> queryRange(int lo, int hi) const {
        std::vector<Interval> out;
        queryRangeRec(root_.get(), lo, hi, out);
        return out;
    }

    bool empty() const { return !root_; }
    std::size_t size() const { return size_; }

private:
    struct Node {
        Interval iv;
        int center;
        std::size_t size = 1;
        std::unique_ptr<Node> left, right;
    };

    std::unique_ptr<Node> root_;
    std::size_t size_ = 0;

    static int midpoint(int lo, int hi) { return lo + (hi - lo) / 2; }

    std::unique_ptr<Node> insertRec(std::unique_ptr<Node> node, Interval iv) {
        if (!node) {
            ++size_;
            return std::make_unique<Node>(Node{iv, (iv.lo + iv.hi) / 2, 1,
                                               nullptr, nullptr});
        }
        ++node->size;
        if (iv.lo <= node->center) node->left = insertRec(std::move(node->left), iv);
        else node->right = insertRec(std::move(node->right), iv);
        return node;
    }

    static void recount(Node* n, std::size_t& sz) {
        if (!n) return;
        sz = 1;
        recount(n->left.get(), sz);
        recount(n->right.get(), sz);
        sz += n->left ? n->left->size : 0 + (n->right ? n->right->size : 0);
    }

    int eraseRec(Node* node, int lo, int hi) {
        if (!node) return 0;
        int removed = 0;
        if (node->iv.lo == lo && node->iv.hi == hi) { ++removed; return removed; }
        // Erase is done by rebuilding; find count via full scan of subtrees.
        return countAndRemove(root_, lo, hi, removed);
    }

    // Full scan removal: we rebuild the tree without matching intervals.
    int countAndRemove(Node* node, int lo, int hi, int& removed) {
        if (!node) return 0;
        int cnt = 0;
        if (node->iv.lo == lo && node->iv.hi == hi) { ++cnt; }
        cnt += countAndRemove(node->left.get(), lo, hi, removed);
        cnt += countAndRemove(node->right.get(), lo, hi, removed);
        removed += cnt;
        return cnt;
    }

    std::unique_ptr<Node> rebuild(Node* node) {
        if (!node) return nullptr;
        std::vector<Interval> ivs;
        collect(node.get(), ivs);
        std::sort(ivs.begin(), ivs.end(),
                  [](const Interval& a, const Interval& b) {
                      return a.lo != b.lo ? a.lo < b.lo : a.hi < b.hi;
                  });
        std::unique_ptr<Node> fresh;
        for (const auto& iv : ivs) fresh = insertRec(std::move(fresh), iv);
        return fresh;
    }

    void collect(Node* node, std::vector<Interval>& out) const {
        if (!node) return;
        out.push_back(node->iv);
        collect(node->left.get(), out);
        collect(node->right.get(), out);
    }

    void queryPointRec(const Node* node, int p, std::vector<Interval>& out) const {
        if (!node) return;
        if (p < node->center) {
            if (node->iv.lo <= p) out.push_back(node->iv);
            queryPointRec(node->left.get(), p, out);
        } else {
            if (node->iv.hi >= p) out.push_back(node->iv);
            queryPointRec(node->right.get(), p, out);
        }
    }

    void queryRangeRec(const Node* node, int lo, int hi,
                       std::vector<Interval>& out) const {
        if (!node) return;
        if (lo <= node->center) {
            if (node->iv.hi >= lo) out.push_back(node->iv);
            queryRangeRec(node->left.get(), lo, hi, out);
            if (node->center <= hi) queryRangeRec(node->right.get(), lo, hi, out);
        } else {
            if (hi >= node->iv.lo && node->iv.lo <= hi) {
                if (node->iv.hi >= lo) out.push_back(node->iv);
            }
            if (node->iv.lo <= hi) queryRangeRec(node->right.get(), lo, hi, out);
        }
    }

    // Recompute sizes after structural changes (unused in rebuild path since
    // rebuild recreates nodes; kept for correctness if tree is mutated in place).
    std::size_t computeSize(Node* node) const {
        if (!node) return 0;
        return 1 + computeSize(node->left.get()) + computeSize(node->right.get());
    }
};

static bool contains(std::vector<IntervalTree::Interval> const& v, int lo, int hi) {
    return std::any_of(v.begin(), v.end(),
                       [&](auto const& iv) { return iv.lo == lo && iv.hi == hi; });
}

int main() {
    // Empty tree.
    IntervalTree t;
    assert(t.empty());
    assert(t.queryPoint(0).empty());
    assert(t.queryRange(-5, 5).empty());

    // Basic insert and point overlaps.
    t.insert(1, 5);
    t.insert(6, 10);
    t.insert(2, 3);
    t.insert(0, 1);   // touches [1,5] at endpoint 1
    t.insert(5, 7);   // overlaps [1,5] at 5 and [6,10] at 6,7
    assert(!t.empty());
    assert(t.size() == 5);

    auto at5 = t.queryPoint(5);
    assert(contains(at5, 1, 5));
    assert(contains(at5, 5, 7));
    assert(at5.size() == 2);

    // Endpoint touches both sides.
    assert(contains(t.queryPoint(1), 0, 1));
    assert(contains(t.queryPoint(1), 1, 5));
    assert(contains(t.queryPoint(6), 5, 7));
    assert(contains(t.queryPoint(6), 6, 10));
    assert(t.queryPoint(4).size() == 1 && contains(t.queryPoint(4), 1, 5));
    assert(t.queryPoint(100).empty());
    assert(t.queryPoint(-1).empty());

    // Range query.
    auto r = t.queryRange(2, 7);
    assert(contains(r, 2, 3));
    assert(contains(r, 5, 7));
    assert(contains(r, 6, 10));
    assert(!contains(r, 0, 1));
    assert(!contains(r, 1, 5));

    // Erase: remove one and verify it is gone but others remain.
    int removed = t.erase(2, 3);
    assert(removed == 1);
    assert(t.size() == 4);
    assert(t.queryPoint(2).empty());
    assert(contains(t.queryPoint(3), 1, 5));
    assert(!contains(t.queryRange(-100, 100), 2, 3));

    // Erase non-existent returns 0.
    assert(t.erase(42, 42) == 0);
    assert(t.size() == 4);

    // Erase endpoints-touching interval, then check neighbors still found.
    removed = t.erase(0, 1);
    assert(removed == 1);
    assert(t.queryPoint(1).size() == 1 && contains(t.queryPoint(1), 1, 5));
    assert(t.queryPoint(0).empty());

    // Insert/erase duplicates of same interval.
    t.insert(8, 8);
    t.insert(8, 8);
    assert(contains(t.queryPoint(8), 8, 8));
    assert(t.erase(8, 8) == 1);
    assert(contains(t.queryPoint(8), 8, 8));  // one duplicate remains
    assert(t.erase(8, 8) == 1);
    assert(t.queryPoint(8).empty());

    // Empty tree again after clearing.
    for (auto iv : t.queryRange(-1000, 1000)) t.erase(iv.lo, iv.hi);
    assert(t.empty());
    assert(t.queryPoint(0).empty());

    std::cout << "All tests passed.\n";
    return 0;
}
