#include <vector>
#include <algorithm>
#include <cassert>
#include <iostream>

using Interval = std::pair<long long, long long>;

class IntervalTree {
    struct Node {
        long long center;
        long long lo, hi;
        std::vector<Interval> left, right; // left contains intervals with hi <= center, right with lo > center
        std::vector<long long> leftChildren, rightChildren;
        Node* leftNode = nullptr;
        Node* rightNode = nullptr;
    };

    struct NodePool {
        std::vector<std::unique_ptr<Node>> nodes;
        Node* alloc() {
            nodes.push_back(std::make_unique<Node>());
            return nodes.back().get();
        }
    } pool;

    Node* root = nullptr;
    std::vector<long long> points; // sorted unique split points

    Node* build(std::vector<Interval>& ivs) {
        if (ivs.empty()) return nullptr;
        Node* nd = pool.alloc();

        // compute center
        long long mn = ivs[0].first, mx = ivs[0].second;
        for (auto& iv : ivs) { mn = std::min(mn, iv.first); mx = std::max(mx, iv.second); }
        nd->center = (mn + mx) / 2;
        nd->lo = mn; nd->hi = mx;

        // partition
        for (auto& iv : ivs) {
            if (iv.second <= nd->center) nd->left.push_back(iv);
            else nd->right.push_back(iv);
        }

        if (!nd->left.empty() || !nd->right.empty()) {
            // collect split points from midpoints of intervals
            points.clear();
            for (auto& iv : ivs) {
                points.push_back((iv.first + iv.second) / 2);
            }
            std::sort(points.begin(), points.end());
            points.erase(std::unique(points.begin(), points.end()), points.end());

            auto it = std::lower_bound(points.begin(), points.end(), nd->center);
            if (it == points.end()) {
                // pick a point > center
                if (points.size() > 1) {
                    for (auto p : points) { if (p > nd->center) { nd->center = p; break; } }
                    it = std::lower_bound(points.begin(), points.end(), nd->center);
                    // re-partition
                    nd->left.clear(); nd->right.clear();
                    for (auto& iv : ivs) {
                        if (iv.second <= nd->center) nd->left.push_back(iv);
                        else nd->right.push_back(iv);
                    }
                }
            }
            if (it == points.end()) {
                // all points == center, leaf
            } else {
                long long split = *it;
                nd->leftChildren.clear(); nd->rightChildren.clear();
                std::vector<Interval> leftIvs, rightIvs;
                for (auto& iv : nd->left) leftIvs.push_back(iv);
                for (auto& iv : nd->right) {
                    if (iv.first <= split) leftIvs.push_back(iv);
                    else rightIvs.push_back(iv);
                }
                // rebuild left intervals that span center go left for recursive child
                nd->leftNode = build(leftIvs);
                nd->rightNode = build(rightIvs);
                // collect child centers
                if (nd->leftNode) nd->leftChildren.push_back(nd->leftNode->center);
                if (nd->rightNode) nd->rightChildren.push_back(nd->rightNode->center);
            }
        }
        return nd;
    }

    void queryNode(Node* nd, long long pt, std::vector<Interval>& res) const {
        if (!nd) return;
        for (auto& iv : nd->left) {
            if (iv.first <= pt) res.push_back(iv);
        }
        for (auto& iv : nd->right) {
            if (iv.first <= pt && iv.second >= pt) res.push_back(iv);
        }
        if (nd->leftNode && pt <= nd->center)
            queryNode(nd->leftNode, pt, res);
        if (nd->rightNode && pt > nd->center)
            queryNode(nd->rightNode, pt, res);
        // if pt equals center, both children may be needed
        if (pt == nd->center) {
            if (nd->leftNode) queryNode(nd->leftNode, pt, res);
        }
    }

public:
    IntervalTree() = default;

    // rebuild from vector of intervals
    void buildFrom(std::vector<Interval> ivs) {
        pool.nodes.clear();
        root = nullptr;
        if (!ivs.empty()) {
            std::sort(ivs.begin(), ivs.end());
            ivs.erase(std::unique(ivs.begin(), ivs.end()), ivs.end());
            root = build(ivs);
        }
    }

    std::vector<Interval> query(long long pt) const {
        std::vector<Interval> res;
        queryNode(root, pt, res);
        std::sort(res.begin(), res.end());
        res.erase(std::unique(res.begin(), res.end()), res.end());
        return res;
    }

    // For testing: count total intervals stored
    size_t size() const { return countSize(root); }
    size_t countSize(Node* nd) const {
        if (!nd) return 0;
        return nd->left.size() + nd->right.size() + countSize(nd->leftNode) + countSize(nd->rightNode);
    }
};

// Brute-force helper for validation
std::vector<Interval> bruteQuery(const std::vector<Interval>& ivs, long long pt) {
    std::vector<Interval> res;
    for (auto& iv : ivs) if (iv.first <= pt && iv.second >= pt) res.push_back(iv);
    std::sort(res.begin(), res.end());
    return res;
}

int main() {
    // Basic overlaps
    {
        std::vector<Interval> ivs = {{1,5},{2,8},{10,15},{3,4}};
        IntervalTree t;
        t.buildFrom(ivs);
        auto r = t.query(3);
        auto expected = bruteQuery(ivs, 3);
        assert(r == expected);
        r = t.query(10);
        expected = bruteQuery(ivs, 10);
        assert(r == expected);
        r = t.query(0);
        expected = bruteQuery(ivs, 0);
        assert(r == expected); // empty
    }

    // Touching endpoints (inclusive)
    {
        std::vector<Interval> ivs = {{1,3},{3,5},{5,7}};
        IntervalTree t;
        t.buildFrom(ivs);
        auto r = t.query(3);
        assert(r.size() == 2); // [1,3] and [3,5]
        r = t.query(5);
        assert(r.size() == 2); // [3,5] and [5,7]
        r = t.query(1);
        assert(r.size() == 1);
        r = t.query(7);
        assert(r.size() == 1);
    }

    // Erase simulation (rebuild without the element)
    {
        std::vector<Interval> ivs = {{1,10},{3,5},{4,8},{6,12}};
        IntervalTree t;
        t.buildFrom(ivs);
        auto r = t.query(5);
        auto expected = bruteQuery(ivs, 5);
        assert(r == expected);

        // "erase" [3,5] and rebuild
        std::vector<Interval> ivs2 = {{1,10},{4,8},{6,12}};
        IntervalTree t2;
        t2.buildFrom(ivs2);
        r = t2.query(5);
        expected = bruteQuery(ivs2, 5);
        assert(r == expected);
        // [3,5] should no longer appear
        for (auto& iv : r) assert(iv != Interval(3,5));
    }

    // Empty tree
    {
        IntervalTree t;
        t.buildFrom({});
        auto r = t.query(5);
        assert(r.empty());
    }

    // Larger random-ish test
    {
        std::vector<Interval> ivs = {{2,9},{3,7},{6,15},{14,20},{1,4},{10,12},{18,25},{5,6},{20,30}};
        IntervalTree t;
        t.buildFrom(ivs);
        for (long long pt = 0; pt <= 35; pt++) {
            auto r = t.query(pt);
            auto expected = bruteQuery(ivs, pt);
            assert(r == expected);
        }
    }

    std::cout << "All tests passed.\n";
    return 0;
}
