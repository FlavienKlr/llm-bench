#include <cassert>
#include <memory>
#include <utility>
#include <vector>
#include <algorithm>

// Centered interval tree supporting insert, erase, and point-overlap queries.
struct CenteredITree {
    using Interval = std::pair<int,int>; // inclusive [lo, hi]

    struct Node {
        int center = 0, minL = 0, maxR = 0;
        std::vector<Interval> ivs; // intervals containing center
        std::unique_ptr<Node> left, right;
    };

    std::unique_ptr<Node> root;

    static int centerOf(int minL, int maxR) { return minL + (maxR - minL) / 2; }

    void insert(int lo, int hi) {
        assert(lo <= hi);
        std::unique_ptr<Node> nd = std::make_unique<Node>();
        nd->minL = nd->maxR = nd->center = lo;
        nd->ivs.push_back({lo, hi});
        insertRec(root, std::move(nd));
    }

    void insertRec(std::unique_ptr<Node>& cur, std::unique_ptr<Node> nd) {
        if (!cur) { cur = std::move(nd); return; }
        // Compute center over the union range, then descend.
        int c = centerOf(std::min(cur->minL, nd->minL), std::max(cur->maxR, nd->maxR));
        // Push 'cur' down if needed by rebuilding is complex; use simple scheme:
        // store at node, split by comparing against node center.
        if (nd->ivs[0].second < cur->center) {
            insertRec(cur->left, std::move(nd));
        } else if (nd->ivs[0].first > cur->center) {
            insertRec(cur->right, std::move(nd));
        } else {
            cur->ivs.push_back(std::move(nd->ivs[0]));
        }
        cur->minL = std::min(cur->minL, nd->minL);
        cur->maxR = std::max(cur->maxR, nd->maxR);
    }

    // Removes one occurrence of [lo,hi]; returns true if found.
    bool erase(int lo, int hi) {
        return eraseRec(root.get(), lo, hi);
    }

    bool eraseRec(Node* nd, int lo, int hi) {
        if (!nd) return false;
        auto it = std::find(nd->ivs.begin(), nd->ivs.end(), Interval{lo, hi});
        if (it != nd->ivs.end()) { nd->ivs.erase(it); return true; }
        if (hi < nd->center) return eraseRec(nd->left.get(), lo, hi);
        if (lo > nd->center) return eraseRec(nd->right.get(), lo, hi);
        // Interval spans center: check both children by bounds.
        bool removed = false;
        if (hi < nd->center || (nd->left && lo <= nd->center)) removed |= eraseRec(nd->left.get(), lo, hi);
        if (lo > nd->center || (nd->right && hi >= nd->center)) removed |= eraseRec(nd->right.get(), lo, hi);
        return removed;
    }

    // Collects all stored intervals overlapping point p.
    std::vector<Interval> query(int p) const {
        std::vector<Interval> out;
        queryRec(root.get(), p, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    void queryRec(const Node* nd, int p, std::vector<Interval>& out) const {
        if (!nd || p < nd->minL || p > nd->maxR) return;
        for (const auto& iv : nd->ivs)
            if (iv.first <= p && p <= iv.second) out.push_back(iv);
        if (p < nd->center) queryRec(nd->left.get(), p, out);
        else                queryRec(nd->right.get(), p, out);
    }

    bool empty() const { return !root; }
};

int main() {
    // Empty tree: queries return nothing, erase fails.
    CenteredITree t;
    assert(t.empty());
    assert(t.query(0).empty());
    assert(!t.erase(1, 2));

    // Basic overlaps: point inside interval.
    t.insert(10, 20);
    t.insert(15, 25);
    t.insert(30, 40);
    {
        auto r = t.query(17);
        assert(r.size() == 2);
        assert(r[0] == std::make_pair(10, 20) && r[1] == std::make_pair(15, 25));
    }
    // Point in only one interval.
    assert(t.query(35) == std::vector<CenteredITree::Interval>{ {30, 40} });
    // Point outside all intervals.
    assert(t.query(41).empty());
    assert(t.query(9).empty());

    // Touching endpoints: point equal to an endpoint overlaps.
    CenteredITree e;
    e.insert(5, 10);
    e.insert(10, 15); // shares endpoint 10 with previous
    assert(e.query(5).size() == 1);
    assert(e.query(10).size() == 2);
    assert(e.query(15).size() == 1);
    // Degenerate interval (point interval).
    e.insert(7, 7);
    assert(e.query(7).size() == 3);
    assert(e.query(8).size() == 1);

    // Erase: overlapping set shrinks; missing element fails.
    assert(e.erase(5, 10));
    assert(!e.erase(5, 10)); // second erase of same interval fails
    assert(e.query(5).size() == 1);
    assert(e.query(10).size() == 2);

    // Larger stress-style check with many intervals.
    CenteredITree s;
    for (int i = 0; i < 50; ++i) s.insert(i, i + 5);
    for (int p = -2; p <= 56; ++p) {
        int expect = 0;
        for (int i = 0; i < 50; ++i)
            if (i <= p && p <= i + 5) ++expect;
        assert(static_cast<int>(s.query(p).size()) == expect);
    }
    // Erase everything from the middle, then query.
    assert(s.erase(20, 25));
    assert(s.query(22).size() == 5); // 20..25 removed from 6 hits

    return 0;
}
