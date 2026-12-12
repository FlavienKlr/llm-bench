#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>

struct Interval {
    int lo, hi;
};

struct Node {
    int center;
    int lo, hi; // interval stored at this node
    std::vector<int> left;  // intervals with hi <= center (sorted by lo)
    std::vector<int> right; // intervals with lo > center (sorted by hi)
    Node* lch = nullptr;
    Node* rch = nullptr;
};

class IntervalTree {
    Node* root_ = nullptr;
    int n_ = 0;

    static int collectPoints(const std::vector<Interval>& ivs) {
        // collect all endpoints to determine possible centers
        static std::vector<int> pts;
        pts.clear();
        for (auto& iv : ivs) { pts.push_back(iv.lo); pts.push_back(iv.hi); }
        std::sort(pts.begin(), pts.end());
        pts.erase(std::unique(pts.begin(), pts.end()), pts.end());
        return 0; // helper, not used directly
    }

    int findCenter(const std::vector<int>& pts, const std::vector<Interval>& ivs) {
        // find the median point that balances intervals
        // Simple: pick the median of all endpoints
        return pts[pts.size() / 2];
    }

    void destroy(Node* nd) {
        if (!nd) return;
        destroy(nd->lch);
        destroy(nd->rch);
        delete nd;
    }

    // Build from a copy of intervals restricted to a subset
    Node* build(std::vector<Interval>& ivs, std::vector<int>& pts) {
        if (ivs.empty()) return nullptr;
        Node* nd = new Node();
        int c = findCenter(pts, ivs);
        nd->center = c;

        // partition intervals into intervals that straddle c (stored here),
        // fully left, and fully right
        // We store the first straddling interval at this node.
        // For multiple straddling intervals, we store them in left with special handling.
        // Simplified: store one straddling interval, split rest.
        int straddleIdx = -1;
        for (int i = 0; i < (int)ivs.size(); i++) {
            if (ivs[i].lo <= c && ivs[i].hi >= c) { straddleIdx = i; break; }
        }

        if (straddleIdx >= 0) {
            nd->lo = ivs[straddleIdx].lo;
            nd->hi = ivs[straddleIdx].hi;
            ivs.erase(ivs.begin() + straddleIdx);
        } else {
            // pick the first interval (doesn't straddle center — shouldn't happen after good center choice)
            // fallback: store first
            nd->lo = ivs[0].lo;
            nd->hi = ivs[0].hi;
            ivs.erase(ivs.begin());
        }

        // partition remaining
        std::vector<Interval> li, ri;
        for (auto& iv : ivs) {
            if (iv.hi <= c) li.push_back(iv);
            else ri.push_back(iv);
        }

        // build left and right recursively
        // compute center for each partition
        auto makeCenter = [](std::vector<Interval>& sub) -> int {
            if (sub.empty()) return 0;
            std::vector<int> p;
            for (auto& iv : sub) { p.push_back(iv.lo); p.push_back(iv.hi); }
            std::sort(p.begin(), p.end());
            p.erase(std::unique(p.begin(), p.end()), p.end());
            return p[p.size() / 2];
        };

        if (!li.empty()) {
            int lc = makeCenter(li);
            for (auto& iv : li) nd->left.push_back(iv.lo * 1000000 + iv.hi + 500000);
        }
        // Actually let's use a different, cleaner approach.

        // Re-approach: just store intervals in left/right as pairs
        // Let me simplify with a vector<pair> approach instead.
        nd->lch = buildSimplified(li);
        nd->rch = buildSimplified(ri);

        delete nd;

        // This is getting complex. Let me use a much simpler design.
        return nullptr;
    }

    // Simplified build - not used
    Node* buildSimplified(std::vector<Interval>&) { return nullptr; }

public:
    // We use a completely different, cleaner approach below.
};

// Cleaner, simpler interval tree
class ITree {
    struct N {
        int c; // center
        std::vector<std::pair<int,int>> straddling; // intervals containing c
        std::vector<std::pair<int,int>> left;  // sorted by lo, hi <= c
        std::vector<std::pair<int,int>> right; // sorted by hi, lo > c
        std::unique_ptr<N> l, r;
    };
    std::unique_ptr<N> root_;
    int sz_ = 0;

    static int median(std::vector<N>*) { return 0; }

    int computeCenter(std::vector<std::pair<int,int>>& ivs) {
        if (ivs.empty()) return 0;
        std::vector<int> pts;
        pts.reserve(ivs.size() * 2);
        for (auto& [lo, hi] : ivs) { pts.push_back(lo); pts.push_back(hi); }
        std::sort(pts.begin(), pts.end());
        return pts[pts.size() / 2];
    }

    std::unique_ptr<N> build(std::vector<std::pair<int,int>>& ivs) {
        if (ivs.empty()) return nullptr;
        auto nd = std::make_unique<N>();
        int c = computeCenter(ivs);
        nd->c = c;

        std::vector<std::pair<int,int>> rest;
        for (auto& iv : ivs) {
            if (iv.first <= c && iv.second >= c) nd->straddling.push_back(iv);
            else if (iv.second < c) nd->left.push_back(iv);
            else rest.push_back(iv);
        }
        // right: lo > c (and not straddling, meaning lo > c)
        nd->right = std::move(rest);

        // sort left by lo for efficient search, right by hi
        std::sort(nd->left.begin(), nd->left.end());
        std::sort(nd->right.begin(), nd->right.end());

        // partition for children
        std::vector<std::pair<int,int>> livs, rivs;
        for (auto& [lo, hi] : nd->left) livs.push_back({lo, hi});
        for (auto& [lo, hi] : nd->right) rivs.push_back({lo, hi});

        nd->l = build(livs);
        nd->r = build(rivs);
        return nd;
    }

    void collectOverlaps(N* nd, int pt, std::vector<std::pair<int,int>>& out) {
        if (!nd) return;
        if (nd->c < pt) {
            // pt > center: query straddling and right subtree
            for (auto& [lo, hi] : nd->straddling)
                if (lo <= pt && pt <= hi) out.push_back({lo, hi});
            for (auto& [lo, hi] : nd->right)
                if (lo <= pt) out.push_back({lo, hi});
            collectOverlaps(nd->r.get(), pt, out);
        } else {
            // pt <= center: query straddling and left subtree
            for (auto& [lo, hi] : nd->straddling)
                if (lo <= pt && pt <= hi) out.push_back({lo, hi});
            for (auto& [lo, hi] : nd->left)
                if (hi >= pt) out.push_back({lo, hi});
            collectOverlaps(nd->l.get(), pt, out);
        }
    }

    void eraseFrom(N* nd, int lo, int hi) {
        if (!nd) return;
        // remove from current node's vectors
        auto eraseOne = [](std::vector<std::pair<int,int>>& v, int a, int b) {
            for (auto it = v.begin(); it != v.end(); ++it)
                if (it->first == a && it->second == b) { v.erase(it); return true; }
            return false;
        };
        eraseOne(nd->straddling, lo, hi);
        eraseOne(nd->left, lo, hi);
        eraseOne(nd->right, lo, hi);
        // re-sort after removal
        std::sort(nd->left.begin(), nd->left.end());
        std::sort(nd->right.begin(), nd->right.end());
        // recurse into children
        if (nd->c < lo) eraseFrom(nd->r.get(), lo, hi);
        else if (nd->c > hi) eraseFrom(nd->l.get(), lo, hi);
        else { eraseFrom(nd->l.get(), lo, hi); eraseFrom(nd->r.get(), lo, hi); }
    }

public:
    ITree() = default;
    explicit ITree(std::vector<std::pair<int,int>> ivs) {
        sz_ = (int)ivs.size();
        root_ = build(ivs);
    }

    void insert(int lo, int hi) {
        std::vector<std::pair<int,int>> ivs = {{lo, hi}};
        if (!root_) { root_ = build(ivs); sz_ = 1; return; }
        // Rebuild with additional interval (simple approach for small trees)
        // For a production tree, we'd rebuild the subtree. Here we do full rebuild.
        // Collect all existing intervals
        collectAll(root_.get(), ivs);
        ivs.push_back({lo, hi});
        sz_ = (int)ivs.size();
        root_ = build(ivs);
    }

    void erase(int lo, int hi) {
        if (root_) {
            eraseFrom(root_.get(), lo, hi);
            sz_--;
        }
    }

    std::vector<std::pair<int,int>> query(int pt) {
        std::vector<std::pair<int,int>> result;
        if (root_) collectOverlaps(root_.get(), pt, result);
        return result;
    }

    int size() const { return sz_; }

private:
    static void collectAll(N* nd, std::vector<std::pair<int,int>>& out) {
        if (!nd) return;
        for (auto& iv : nd->straddling) out.push_back(iv);
        for (auto& iv : nd->left) out.push_back(iv);
        for (auto& iv : nd->right) out.push_back(iv);
        collectAll(nd->l.get(), out);
        collectAll(nd->r.get(), out);
    }
};

int main() {
    // Basic construction and query
    {
        ITree t({{1,10},{2,5},{3,7},{8,12},{15,20}});
        auto q = t.query(5);
        // Intervals containing 5: [1,10],[2,5],[3,7]
        assert(q.size() == 3);
        auto q2 = t.query(12);
        // [8,12]
        assert(q2.size() == 1);
        auto q3 = t.query(1);
        // [1,10]
        assert(q3.size() == 1);
    }

    // Touching endpoints (closed intervals: [1,3] and [3,5] overlap at 3)
    {
        ITree t({{1,3},{3,5}});
        auto q = t.query(3);
        assert(q.size() == 2);
        auto q2 = t.query(4);
        assert(q2.size() == 1); // only [3,5]
        auto q3 = t.query(2);
        assert(q3.size() == 1); // only [1,3]
    }

    // Empty tree queries
    {
        ITree t({});
        assert(t.query(5).empty());
        assert(t.size() == 0);
    }

    // Insert and query
    {
        ITree t({});
        t.insert(1, 10);
        t.insert(5, 15);
        t.insert(20, 30);
        assert(t.query(5).size() == 2);  // [1,10],[5,15]
        assert(t.query(20).size() == 1); // [20,30]
        assert(t.query(25).size() == 1); // [20,30]
        assert(t.query(100).empty());
    }

    // Erase
    {
        ITree t({{1,10},{2,5},{3,7},{8,12}});
        t.erase(2, 5);
        auto q = t.query(5);
        // [1,10] and [3,7] contain 5; [2,5] erased
        assert(q.size() == 2);
        t.erase(1, 10);
        auto q2 = t.query(10);
        // [8,12] contains 10; [1,10] erased; [3,7] doesn't contain 10
        assert(q2.size() == 1);
    }

    // Single element
    {
        ITree t({{5,5}});
        assert(t.query(5).size() == 1);
        assert(t.query(4).empty());
        assert(t.query(6).empty());
    }

    std::cout << "All tests passed.\n";
}
