#include <vector>
#include <algorithm>
#include <cassert>
#include <iostream>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const { return lo < o.lo; }
};

class IntervalTree {
    std::vector<Interval> ivs;
    struct Node {
        int center;
        int left, right;           // child indices, -1 if leaf
        std::vector<Interval> ivs; // intervals containing center
        std::vector<int> children; // child node indices
    };
    std::vector<Node> nodes;
    int maxDepth;

    int build(std::vector<Interval>& sorted, int l, int r, int depth) {
        if (l > r) return -1;
        Node nd;
        // find center point (median of left endpoints or endpoints)
        // collect all endpoints in range
        std::vector<int> pts;
        for (int i = l; i <= r; ++i) {
            pts.push_back(sorted[i].lo);
            pts.push_back(sorted[i].hi);
        }
        std::sort(pts.begin(), pts.end());
        pts.erase(std::unique(pts.begin(), pts.end()), pts.end());
        if (pts.empty()) return -1;

        // choose median point as center
        nd.center = pts[pts.size() / 2];

        // partition intervals
        std::vector<Interval> contains, lefts, rights;
        for (int i = l; i <= r; ++i) {
            if (sorted[i].lo <= nd.center && nd.center <= sorted[i].hi)
                nd.ivs.push_back(sorted[i]);
            else if (sorted[i].hi < nd.center)
                lefts.push_back(sorted[i]);
            else
                rights.push_back(sorted[i]);
        }

        if (contains.empty() && lefts.empty() && rights.empty()) return -1;

        int idx = (int)nodes.size();
        nodes.push_back(std::move(nd));

        if (depth >= maxDepth) {
            // leaf: put everything in ivs (store all sorted by lo)
            std::vector<Interval>& all = nodes[idx].ivs;
            for (auto& x : lefts) all.push_back(x);
            for (auto& x : rights) all.push_back(x);
            std::sort(all.begin(), all.end());
            return idx;
        }

        if (!lefts.empty()) {
            std::sort(lefts.begin(), lefts.end());
            int c = build(lefts, 0, (int)lefts.size()-1, depth+1);
            nodes[idx].children.push_back(c);
            nodes[idx].left = c;
        }
        if (!rights.empty()) {
            std::sort(rights.begin(), rights.end());
            int c = build(rights, 0, (int)rights.size()-1, depth+1);
            nodes[idx].children.push_back(c);
            nodes[idx].right = c;
        }
        if (nodes[idx].left == 0) nodes[idx].left = -1;
        if (nodes[idx].right == 0) nodes[idx].right = -1;
        return idx;
    }

    void collectQuery(int nodeIdx, int pt, std::vector<Interval>& out) const {
        if (nodeIdx < 0) return;
        const Node& nd = nodes[nodeIdx];
        // check all intervals stored in this node
        if (nd.center >= pt) {
            // ivs are sorted by lo; intervals containing center with hi >= pt
            // but also left children could contain pt
            for (const auto& iv : nd.ivs) {
                if (iv.lo <= pt && pt <= iv.hi) out.push_back(iv);
            }
        } else {
            for (const auto& iv : nd.ivs) {
                if (iv.lo <= pt && pt <= iv.hi) out.push_back(iv);
            }
        }
        if (pt < nd.center) {
            if (nd.left >= 0) collectQuery(nd.left, pt, out);
        } else {
            if (nd.right >= 0) collectQuery(nd.right, pt, out);
        }
    }

    void collectAll(int nodeIdx, std::vector<Interval>& out) const {
        if (nodeIdx < 0) return;
        const Node& nd = nodes[nodeIdx];
        for (const auto& iv : nd.ivs) out.push_back(iv);
        for (int c : nd.children) collectAll(c, out);
    }

public:
    IntervalTree() : maxDepth(0) {}

    void buildFrom(std::vector<Interval> v) {
        nodes.clear();
        ivs = v;
        if (ivs.empty()) return;
        int n = (int)ivs.size();
        maxDepth = std::max(1, (int)(std::log2(n)) + 1);
        std::sort(ivs.begin(), ivs.end());
        root = build(ivs, 0, n-1, 0);
    }

private:
    int root = -1;

public:
    std::vector<Interval> query(int pt) const {
        std::vector<Interval> res;
        collectQuery(root, pt, res);
        return res;
    }

    // Rebuild-based approach for simplicity (no efficient erase)
    void insert(const Interval& iv) {
        ivs.push_back(iv);
        buildFrom(ivs);
    }

    bool erase(const Interval& iv) {
        auto it = std::find(ivs.begin(), ivs.end(), iv);
        if (it == ivs.end()) return false;
        ivs.erase(it);
        buildFrom(ivs);
        return true;
    }

    bool empty() const { return ivs.empty(); }
    size_t size() const { return ivs.size(); }
};

int main() {
    // Test empty tree
    {
        IntervalTree t;
        t.buildFrom({});
        assert(t.empty());
        assert(t.query(5).empty());
        assert(t.query(0).empty());
    }

    // Basic overlap test
    {
        IntervalTree t;
        std::vector<Interval> ivs = {{1,5},{3,8},{10,15},{6,9}};
        t.buildFrom(ivs);
        assert(!t.empty());
        assert(t.size() == 4);

        auto q0 = t.query(0);
        assert(q0.empty()); // no interval covers 0

        auto q1 = t.query(1);
        assert(q1.size() == 1); // {1,5}

        auto q4 = t.query(4);
        assert(q4.size() == 2); // {1,5},{3,8}

        auto q7 = t.query(7);
        assert(q7.size() == 2); // {3,8},{6,9}

        auto q10 = t.query(10);
        assert(q10.size() == 1); // {10,15}

        auto q20 = t.query(20);
        assert(q20.empty());
    }

    // Touching endpoints
    {
        IntervalTree t;
        std::vector<Interval> ivs = {{1,5},{5,10}};
        t.buildFrom(ivs);

        auto q5 = t.query(5);
        assert(q5.size() == 2); // both intervals contain point 5

        auto q3 = t.query(3);
        assert(q3.size() == 1); // only {1,5}
    }

    // Erase test
    {
        IntervalTree t;
        std::vector<Interval> ivs = {{1,5},{3,8},{10,15}};
        t.buildFrom(ivs);

        assert(t.size() == 3);
        assert(t.erase({3,8}));
        assert(t.size() == 2);

        auto q4 = t.query(4);
        assert(q4.size() == 1); // only {1,5}

        auto q6 = t.query(6);
        assert(q6.empty()); // {3,8} erased, no interval covers 6

        assert(!t.erase({100,200})); // erase non-existent
        assert(t.size() == 2);
    }

    // Single interval
    {
        IntervalTree t;
        t.buildFrom({{2,4}});
        assert(t.query(2).size() == 1);
        assert(t.query(4).size() == 1);
        assert(t.query(3).size() == 1);
        assert(t.query(1).empty());
        assert(t.query(5).empty());
    }

    // Many intervals
    {
        IntervalTree t;
        std::vector<Interval> ivs;
        for (int i = 0; i < 50; ++i) {
            ivs.push_back({i, i + 5});
        }
        t.buildFrom(ivs);
        assert(t.size() == 50);

        auto q25 = t.query(25);
        // intervals [i, i+5] that contain 25: i <= 25 and i+5 >= 25 => 20 <= i <= 25 => 6 intervals
        assert(q25.size() == 6);

        auto q0 = t.query(0);
        // i <= 0 and i+5 >= 0 => i=0 only => 1
        assert(q0.size() == 1);

        assert(t.erase({20, 25}));
        auto q25b = t.query(25);
        assert(q25b.size() == 5);
    }

    std::cout << "All tests passed." << std::endl;
    return 0;
}
