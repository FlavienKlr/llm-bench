#include <cassert>
#include <algorithm>
#include <memory>
#include <vector>

struct Interval {
    int low, high;
};
inline bool operator==(const Interval& a, const Interval& b) {
    return a.low == b.low && a.high == b.high;
}

// Centered interval tree: each node stores a center point; every interval
// kept in a node contains that center. Intervals entirely left/right of the
// center are pushed down into the corresponding child subtree.
struct Node {
    int center;
    std::vector<Interval> ivs;               // every interval contains `center`
    std::unique_ptr<Node> left, right;
    explicit Node(int c) : center(c) {}
};

class IntervalTree {
public:
    void insert(Interval iv) {
        assert(iv.low <= iv.high);
        if (!root_) {
            root_ = std::make_unique<Node>((iv.low + iv.high) / 2);
            root_->ivs.push_back(iv);
            return;
        }
        insertRec(root_.get(), iv);
    }

    // Removes one occurrence of `iv`; returns true if it was found.
    bool erase(const Interval& iv) {
        return root_ && eraseRec(root_.get(), iv);
    }

    // All intervals [l, h] with l <= p <= h (closed intervals, touching counts).
    std::vector<Interval> queryPoint(int p) const {
        std::vector<Interval> out;
        if (root_) queryRec(root_.get(), p, out);
        return out;
    }

private:
    std::unique_ptr<Node> root_;

    static void insertRec(Node* n, const Interval& iv) {
        if (iv.low <= n->center && n->center <= iv.high) {
            n->ivs.push_back(iv);
            return;
        }
        std::unique_ptr<Node>& child = (iv.high < n->center) ? n->left : n->right;
        if (!child) child = std::make_unique<Node>((iv.low + iv.high) / 2);
        insertRec(child.get(), iv);
    }

    static bool eraseRec(Node* n, const Interval& iv) {
        if (iv.low <= n->center && n->center <= iv.high) {
            auto it = std::find(n->ivs.begin(), n->ivs.end(), iv);
            if (it != n->ivs.end()) { n->ivs.erase(it); return true; }
            return false;
        }
        if (iv.high < n->center) return n->left  ? eraseRec(n->left.get(),  iv) : false;
        return n->right ? eraseRec(n->right.get(), iv) : false;
    }

    static void queryRec(const Node* n, int p, std::vector<Interval>& out) const {
        if (p < n->center) {
            // All node intervals have high >= center > p; need only low <= p.
            for (const auto& iv : n->ivs) if (iv.low <= p) out.push_back(iv);
            if (n->left) queryRec(n->left.get(), p, out);
        } else if (p == n->center) {
            // Every interval in this node contains the center, hence p.
            out.insert(out.end(), n->ivs.begin(), n->ivs.end());
        } else {
            // All node intervals have low <= center < p; need only high >= p.
            for (const auto& iv : n->ivs) if (iv.high >= p) out.push_back(iv);
            if (n->right) queryRec(n->right.get(), p, out);
        }
    }
};

int main() {
    IntervalTree t;
    assert(t.queryPoint(0).empty());        // query on empty tree
    assert(!t.erase({4, 9}));               // erase from empty tree

    t.insert({1, 5});
    t.insert({6, 10});
    t.insert({2, 20});
    t.insert({12, 15});
    t.insert({12, 15});                     // duplicate interval

    auto r = t.queryPoint(7);               // interior overlap
    assert(r.size() == 1 && r[0] == Interval{6, 10});

    r = t.queryPoint(3);                    // covered by two intervals
    assert(r.size() == 2);
    assert(std::find(r.begin(), r.end(), Interval{1, 5})  != r.end());
    assert(std::find(r.begin(), r.end(), Interval{2, 20}) != r.end());

    r = t.queryPoint(13);                   // both copies of the duplicate
    assert(r.size() == 2);

    IntervalTree t2;                        // touching endpoints
    t2.insert({3, 7});
    assert(t2.queryPoint(3).size() == 1);
    assert(t2.queryPoint(7).size() == 1);
    assert(t2.queryPoint(2).empty());
    assert(t2.queryPoint(8).empty());

    IntervalTree t3;                        // single-point interval
    t3.insert({4, 4});
    assert(t3.queryPoint(4).size() == 1);
    assert(t3.queryPoint(5).empty());

    assert(t.erase({6, 10}));
    assert(t.queryPoint(7).empty());
    assert(!t.erase({6, 10}));              // already erased
    assert(!t.erase({100, 200}));           // never inserted
    assert(t.erase({12, 15}));              // erase one duplicate copy
    assert(t.queryPoint(13).size() == 1);
    assert(t.erase({12, 15}));
    assert(t.queryPoint(13).empty());

    r = t.queryPoint(10);                   // only [2,20] covers 10 now
    assert(r.size() == 1 && r[0] == Interval{2, 20});
    r = t.queryPoint(1);                    // [1,5] untouched
    assert(r.size() == 1 && r[0] == Interval{1, 5});

    // Brute-force cross-check on many mutually overlapping intervals.
    IntervalTree big;
    std::vector<Interval> all;
    for (int i = 0; i < 200; ++i) {
        big.insert(Interval{i, i + 10});
        all.push_back(Interval{i, i + 10});
    }
    for (int p = -5; p <= 215; ++p) {
        int expect = 0;
        for (const auto& iv : all) if (iv.low <= p && p <= iv.high) ++expect;
        assert(big.queryPoint(p).size() == static_cast<std::size_t>(expect));
    }

    assert(true);
    return 0;
}
