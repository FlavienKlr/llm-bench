#include <algorithm>
#include <cassert>
#include <iostream>
#include <memory>
#include <vector>

struct Interval {
    int lo, hi;
    bool overlapsPoint(int p) const { return lo <= p && p <= hi; }
};

// Centered interval tree.
struct Node {
    int median = 0;
    std::vector<Interval> centered;  // intervals containing median, sorted by lo
    std::unique_ptr<Node> left, right;
};

static void collectAll(const Node* n, std::vector<Interval>& out) {
    if (!n) return;
    out.insert(out.end(), n->centered.begin(), n->centered.end());
    collectAll(n->left.get(), out);
    collectAll(n->right.get(), out);
}

static std::unique_ptr<Node> build(std::vector<Interval> iv) {
    if (iv.empty()) return nullptr;
    auto node = std::make_unique<Node>();
    size_t mid = iv.size() / 2;
    std::nth_element(iv.begin(), iv.begin() + mid, iv.end(),
                     [](const Interval& a, const Interval& b) { return a.lo < b.lo; });
    node->median = iv[mid].lo;
    std::vector<Interval> leftIv, rightIv;
    for (const auto& in : iv) {
        if (in.lo <= node->median && in.hi >= node->median) node->centered.push_back(in);
        else if (in.hi < node->median) leftIv.push_back(in);
        else rightIv.push_back(in);
    }
    std::sort(node->centered.begin(), node->centered.end(),
              [](const Interval& a, const Interval& b) { return a.lo < b.lo; });
    node->left = build(std::move(leftIv));
    node->right = build(std::move(rightIv));
    return node;
}

class IntervalTree {
public:
    void insert(Interval iv) {
        if (!root) { root = std::make_unique<Node>(); }
        std::vector<Interval> all;
        collectAll(root.get(), all);
        all.push_back(iv);
        root = build(std::move(all));
    }

    bool erase(Interval iv) {
        std::vector<Interval> all;
        collectAll(root.get(), all);
        size_t i = 0;
        for (; i < all.size(); ++i)
            if (all[i].lo == iv.lo && all[i].hi == iv.hi) break;
        if (i == all.size()) return false;
        all.erase(all.begin() + i);
        root = build(std::move(all));
        return true;
    }

    // Appends all intervals overlapping point p to out.
    void query(int p, std::vector<Interval>& out) const { query(root.get(), p, out); }

private:
    std::unique_ptr<Node> root;

    void query(const Node* n, int p, std::vector<Interval>& out) const {
        if (!n) return;
        if (p < n->median) {
            query(n->left.get(), p, out);
            for (const auto& in : n->centered) {  // sorted by lo
                if (in.lo > p) break;             // hi >= median > p, so overlap iff lo <= p
                out.push_back(in);
            }
        } else {
            query(n->right.get(), p, out);
            for (const auto& in : n->centered) {  // sorted by lo, scan all
                if (in.hi >= p) out.push_back(in);
            }
        }
    }
};

static int countOverlaps(const IntervalTree& t, int p) {
    std::vector<Interval> res;
    t.query(p, res);
    return static_cast<int>(res.size());
}

int main() {
    // Empty tree.
    IntervalTree empty;
    assert(countOverlaps(empty, 0) == 0);
    assert(!empty.erase({1, 5}));

    IntervalTree t;
    t.insert({1, 10});
    t.insert({2, 3});
    t.insert({15, 20});
    t.insert({15, 23});
    t.insert({6, 9});
    t.insert({12, 14});

    // Basic overlaps.
    assert(countOverlaps(t, 7) == 2);   // {1,10}, {6,9}
    assert(countOverlaps(t, 1) == 1);   // {1,10}
    assert(countOverlaps(t, 10) == 1);
    assert(countOverlaps(t, 16) == 2);  // {15,20}, {15,23}
    assert(countOverlaps(t, 21) == 0);

    // Touching endpoints count as overlap (closed intervals).
    assert(countOverlaps(t, 2) == 2);   // {1,10}, {2,3}
    assert(countOverlaps(t, 3) == 2);
    assert(countOverlaps(t, 12) == 1);

    // Verify query results are exactly the expected ones.
    std::vector<Interval> res;
    t.query(7, res);
    std::sort(res.begin(), res.end(), [](const Interval& a, const Interval& b) { return a.lo < b.lo; });
    assert(res.size() == 2);
    assert(res[0].lo == 1 && res[0].hi == 10);
    assert(res[1].lo == 6 && res[1].hi == 9);

    // Erase.
    assert(t.erase({6, 9}));
    assert(countOverlaps(t, 7) == 1);
    assert(!t.erase({6, 9}));  // already gone
    t.erase({1, 10});
    assert(countOverlaps(t, 3) == 1);  // only {2,3}

    // Erase everything; tree must be empty again.
    t.erase({2, 3});
    t.erase({12, 14});
    t.erase({15, 20});
    t.erase({15, 23});
    assert(countOverlaps(t, 7) == 0);
    assert(countOverlaps(t, 100) == 0);

    std::cout << "all tests passed\n";
    return 0;
}
