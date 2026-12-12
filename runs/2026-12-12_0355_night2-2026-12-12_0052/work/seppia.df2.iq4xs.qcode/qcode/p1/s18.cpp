#include <cassert>
#include <vector>
#include <algorithm>

struct Interval {
    int lo, hi;
};

struct Node {
    int center;
    std::vector<Interval> intervals;
    std::vector<Node*> left, right;
};

class IntervalTree {
    Node* root = nullptr;
    void destroy(Node* n) {
        if (!n) return;
        for (auto* c : n->left) destroy(c);
        for (auto* c : n->right) destroy(c);
        delete n;
    }
    void build(std::vector<Interval>& ivs) {
        if (ivs.empty()) return;
        int mn = ivs[0].lo, mx = ivs[0].hi;
        for (auto& iv : ivs) { mn = std::min(mn, iv.lo); mx = std::max(mx, iv.hi); }
        int center = (mn + mx) / 2;
        root = new Node{center, {}, {}, {}};
        std::vector<Interval> leftIvs, rightIvs;
        for (auto& iv : ivs) {
            if (iv.hi < center) leftIvs.push_back(iv);
            else if (iv.lo > center) rightIvs.push_back(iv);
            else root->intervals.push_back(iv);
        }
        if (!leftIvs.empty()) {
            root->left.push_back(new Node{});
            buildSub(leftIvs, root->left.back());
        }
        if (!rightIvs.empty()) {
            root->right.push_back(new Node{});
            buildSub(rightIvs, root->right.back());
        }
    }
    void buildSub(std::vector<Interval>& ivs, Node* node) {
        int mn = ivs[0].lo, mx = ivs[0].hi;
        for (auto& iv : ivs) { mn = std::min(mn, iv.lo); mx = std::max(mx, iv.hi); }
        node->center = (mn + mx) / 2;
        node->intervals.clear();
        node->left.clear();
        node->right.clear();
        std::vector<Interval> leftIvs, rightIvs;
        for (auto& iv : ivs) {
            if (iv.hi < node->center) leftIvs.push_back(iv);
            else if (iv.lo > node->center) rightIvs.push_back(iv);
            else node->intervals.push_back(iv);
        }
        if (!leftIvs.empty()) {
            Node* n = new Node{};
            node->left.push_back(n);
            buildSub(leftIvs, n);
        }
        if (!rightIvs.empty()) {
            Node* n = new Node{};
            node->right.push_back(n);
            buildSub(rightIvs, n);
        }
    }
    void query(Node* n, int pt, std::vector<Interval>& res) const {
        if (!n) return;
        for (auto& iv : n->intervals) {
            if (iv.lo <= pt && pt <= iv.hi) res.push_back(iv);
        }
        if (pt < n->center) {
            for (auto* c : n->left) query(c, pt, res);
        } else {
            for (auto* c : n->right) query(c, pt, res);
        }
    }
public:
    ~IntervalTree() { destroy(root); }
    void build(const std::vector<Interval>& ivs) {
        destroy(root); root = nullptr;
        if (!ivs.empty()) build(const_cast<std::vector<Interval>&>(ivs));
    }
    std::vector<Interval> queryPoint(int pt) const {
        std::vector<Interval> res;
        query(root, pt, res);
        return res;
    }
    bool empty() const { return root == nullptr; }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        auto res = t.queryPoint(0);
        assert(res.empty());
    }

    // Basic overlaps
    {
        IntervalTree t;
        std::vector<Interval> ivs = {{1,5},{6,10},{3,8},{12,15}};
        t.build(ivs);
        assert(!t.empty());

        // Query point 4: overlaps {1,5} and {3,8}
        auto res = t.queryPoint(4);
        bool has15 = false, has38 = false;
        for (auto& r : res) {
            if (r.lo == 1 && r.hi == 5) has15 = true;
            if (r.lo == 3 && r.hi == 8) has38 = true;
        }
        assert(has15 && has38);

        // Query point 7: overlaps {6,10} and {3,8}
        res = t.queryPoint(7);
        bool has610 = false, has38b = false;
        for (auto& r : res) {
            if (r.lo == 6 && r.hi == 10) has610 = true;
            if (r.lo == 3 && r.hi == 8) has38b = true;
        }
        assert(has610 && has38b);

        // Query point 20: no overlaps
        res = t.queryPoint(20);
        assert(res.empty());
    }

    // Touching endpoints (inclusive)
    {
        IntervalTree t;
        std::vector<Interval> ivs = {{2,4},{4,6},{6,8}};
        t.build(ivs);

        // Point 4 should match {2,4} and {4,6}
        auto res = t.queryPoint(4);
        assert(res.size() >= 2);
        bool has24 = false, has46 = false;
        for (auto& r : res) {
            if (r.lo == 2 && r.hi == 4) has24 = true;
            if (r.lo == 4 && r.hi == 6) has46 = true;
        }
        assert(has24 && has46);

        // Point 6 should match {4,6} and {6,8}
        res = t.queryPoint(6);
        has46 = false; bool has68 = false;
        for (auto& r : res) {
            if (r.lo == 4 && r.hi == 6) has46 = true;
            if (r.lo == 6 && r.hi == 8) has68 = true;
        }
        assert(has46 && has68);
    }

    // Single interval tree
    {
        IntervalTree t;
        std::vector<Interval> ivs = {{3,7}};
        t.build(ivs);
        auto res = t.queryPoint(3);
        assert(res.size() == 1);
        assert(res[0].lo == 3 && res[0].hi == 7);
        res = t.queryPoint(7);
        assert(res.size() == 1);
        res = t.queryPoint(8);
        assert(res.empty());
    }

    // Large-ish test
    {
        IntervalTree t;
        std::vector<Interval> ivs;
        for (int i = 0; i < 50; ++i) {
            ivs.push_back({i * 2, i * 2 + 3});
        }
        t.build(ivs);
        // Point 10: intervals [8,11],[10,13] overlap
        auto res = t.queryPoint(10);
        assert(res.size() >= 2);
        bool found = false;
        for (auto& r : res) {
            if (r.lo == 8 && r.hi == 11) { found = true; break; }
        }
        assert(found);
    }

    return 0;
}
