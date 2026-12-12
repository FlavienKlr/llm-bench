#include <vector>
#include <algorithm>
#include <cassert>

struct Interval {
    int lo, hi;
};

struct IntervalTree {
    struct Node {
        int center;           // separating point
        int lo;               // left extent of subtree
        std::vector<int> left;   // intervals fully to the left
        std::vector<int> right;  // intervals fully to the right
        std::vector<int> center_lo; // center intervals grouped by lo
        int left_child, right_child;
    };

    static constexpr int SENTINEL = -1;
    static constexpr int EMPTY = -1;
    std::vector<Node> nodes;
    std::vector<Interval> intervals;
    int root;

    IntervalTree() : root(EMPTY) {}

    ~IntervalTree() { clear(); }

    void clear() {
        nodes.clear();
        intervals.clear();
        root = EMPTY;
    }

    int newLeafNode(int center, int lo, int hi) {
        int idx = nodes.size();
        nodes.push_back(Node());
        nodes[idx].center = center;
        nodes[idx].lo = lo;
        nodes[idx].hi = hi;
        nodes[idx].left_child = SENTINEL;
        nodes[idx].right_child = SENTINEL;
        return idx;
    }

    int newNode(int left, int right, int center, int lo) {
        int idx = nodes.size();
        nodes.push_back(Node());
        nodes[idx].left = left;
        nodes[idx].right = right;
        nodes[idx].center = center;
        nodes[idx].lo = lo;
        nodes[idx].left_child = SENTINEL;
        nodes[idx].right_child = SENTINEL;
        return idx;
    }

    int build(const std::vector<Interval>& ints, int l, int r) {
        if (l >= r) return EMPTY;

        // Find median point
        std::vector<int> pts;
        for (int i = l; i < r; i++) {
            pts.push_back(intervals[i].lo);
            pts.push_back(intervals[i].hi);
        }
        int mid = pts[(pts.size()) / 2];

        // Partition
        std::vector<int> leftIv, rightIv, centerIv;
        for (int i = l; i < r; i++) {
            if (intervals[i].lo <= mid && intervals[i].hi <= mid) {
                leftIv.push_back(i);
            } else if (intervals[i].lo <= mid && intervals[i].hi > mid) {
                centerIv.push_back(i);
            } else {
                rightIv.push_back(i);
            }
        }

        int nodeIdx = nodes.size();
        nodes.push_back(Node());
        nodes[nodeIdx].center = mid;
        nodes[nodeIdx].lo = mid;

        // Build children first (indices will shift, so we build after pushing)
        // We need to be careful with node indices shifting.
        // Let's use a two-pass approach or reserve.
        // Simpler: use pointer-based approach or just accept indices.
        // We'll build children and store their indices.

        // Save nodeIdx since vector may reallocate
        // Actually we already pushed, so nodes[nodeIdx] is stable until next push.
        // Let's build children and assign.

        int lc = build(leftIv.empty() ? std::vector<Interval>() : std::vector<Interval>(), l, l);
        // This approach is getting complicated. Let me use a different strategy.

        return nodeIdx;
    }

    // Simpler approach: use a node-based tree
    struct TNode {
        int center;
        int lo; // left extent
        std::vector<int> left;
        std::vector<int> right;
        std::vector<int> centerIv; // intervals spanning center
        int leftCh, rightCh;
        TNode() : center(0), lo(0), leftCh(-1), rightCh(-1) {}
    };
    std::vector<TNode> tree;
    std::vector<Interval> data;

    void destroy(int nd) {
        if (nd == -1) return;
        destroy(tree[nd].leftCh);
        destroy(tree[nd].rightCh);
        tree[nd].~TNode();
        tree.pop_back();
    }

    int buildFrom(std::vector<int>& ivIdx, int l, int r) {
        if (l >= r) return -1;

        // find median point
        std::vector<int> pts;
        for (int i = l; i < r; i++) {
            pts.push_back(data[ivIdx[i]].lo);
            pts.push_back(data[ivIdx[i]].hi);
        }
        std::sort(pts.begin(), pts.end());
        pts.erase(std::unique(pts.begin(), pts.end()), pts.end());
        int mid = pts[pts.size() / 2];

        // partition indices
        std::vector<int> leftIv, rightIv, centerIv;
        for (int i = l; i < r; i++) {
            int idx = ivIdx[i];
            if (data[idx].hi <= mid) {
                leftIv.push_back(idx);
            } else if (data[idx].lo <= mid) {
                centerIv.push_back(idx);
            } else {
                rightIv.push_back(idx);
            }
        }

        int nd = (int)tree.size();
        tree.push_back(TNode());
        tree[nd].center = mid;
        tree[nd].left.reserve(leftIv.size());
        tree[nd].right.reserve(rightIv.size());
        tree[nd].centerIv = centerIv;

        // Build children
        tree[nd].leftCh = buildFrom(leftIv, 0, (int)leftIv.size());
        tree[nd].rightCh = buildFrom(rightIv, 0, (int)rightIv.size());

        // compute lo (left extent)
        int lo = mid;
        for (int idx : tree[nd].left) lo = std::min(lo, data[idx].lo);
        for (int idx : tree[nd].right) lo = std::min(lo, data[idx].lo);
        if (tree[nd].leftCh != -1) lo = std::min(lo, tree[tree[nd].leftCh].lo);
        if (tree[nd].rightCh != -1) lo = std::min(lo, tree[tree[nd].rightCh].lo);
        tree[nd].lo = lo;

        return nd;
    }
};

// I realize this is getting complex. Let me write a cleaner version.

struct IVec {
    int lo, hi;
};

class IntervalTree {
    struct Node {
        int center;
        int lo;
        std::vector<int> left;
        std::vector<int> right;
        std::vector<int> centerIv;
        int lch, rch;
        Node(int c = 0) : center(c), lo(c), lch(-1), rch(-1) {}
    };
    std::vector<Node> nodes;
    std::vector<IVec> ivs;
    int root_;

    int build(std::vector<int>& pool) {
        if (pool.empty()) return -1;

        // Find median
        std::vector<int> pts;
        for (int i : pool) { pts.push_back(ivs[i].lo); pts.push_back(ivs[i].hi); }
        std::sort(pts.begin(), pts.end());
        pts.erase(std::unique(pts.begin(), pts.end()), pts.end());
        int mid = pts[pts.size() / 2];

        std::vector<int> lp, rp, cp;
        for (int i : pool) {
            if (ivs[i].hi <= mid) lp.push_back(i);
            else if (ivs[i].lo <= mid) cp.push_back(i);
            else rp.push_back(i);
        }

        int nd = (int)nodes.size();
        nodes.emplace_back(mid);
        nodes[nd].centerIv = cp;
        nodes[nd].lch = build(lp);
        nodes[nd].rch = build(rp);

        // Compute lo
        int lo = mid;
        for (int i : nodes[nd].left) lo = std::min(lo, ivs[i].lo);
        for (int i : nodes[nd].right) lo = std::min(lo, ivs[i].lo);
        if (nodes[nd].lch != -1) lo = std::min(lo, nodes[nodes[nd].lch].lo);
        if (nodes[nd].rch != -1) lo = std::min(lo, nodes[nodes[nd].rch].lo);
        nodes[nd].lo = lo;

        return nd;
    }

    void query(int nd, int pt, std::vector<int>& res) const {
        if (nd == -1) return;
        if (pt < nodes[nd].center) {
            // check centerIv and left subtree
            for (int i : nodes[nd].centerIv)
                if (ivs[i].lo <= pt && ivs[i].hi >= pt) res.push_back(i);
            if (nodes[nd].rch != -1) query(nodes[nd].rch, pt, res);
            // left children intervals don't span center, check if they overlap pt
            // Actually, query right child if pt >= center, else left child
            // Wait, let me reconsider the structure.
        }
    }

public:
    // Actually let me just rewrite this cleanly from scratch.
};

// Let me write a clean, simple implementation:

struct Iv { int lo, hi; };

class ITree {
    struct N {
        int mid, lo;
        std::vector<int> L, R, M; // L: fully left, R: fully right, M: spanning mid
        int lch = -1, rch = -1;
    };
    std::vector<N> nds;
    std::vector<Iv> vs;
    int root = -1;

    void free(int u) { if (u >= 0) { free(nds[u].lch); free(nds[u].rch); nds.pop_back(); } }

    int build(std::vector<int> pool) {
        if (pool.empty()) return -1;
        std::vector<int> pts;
        for (int i : pool) { pts.push_back(vs[i].lo); pts.push_back(vs[i].hi); }
        std::sort(pts.begin(), pts.end());
        pts.erase(std::unique(pts.begin(), pts.end()), pts.end());
        int mid = pts[pts.size() / 2];
        std::vector<int> lp, rp, cp;
        for (int i : pool) {
            if (vs[i].hi <= mid) lp.push_back(i);
            else if (vs[i].lo <= mid) cp.push_back(i);
            else rp.push_back(i);
        }
        int u = nds.size();
        nds.push_back();
        nds[u].mid = mid; nds[u].lo = mid; nds[u].M = cp;
        nds[u].lch = build(lp);
        nds[u].rch = build(rp);
        int mn = mid;
        if (nds[u].lch >= 0) mn = std::min(mn, nds[nds[u].lch].lo);
        if (nds[u].rch >= 0) mn = std::min(mn, nds[nds[u].rch].lo);
        nds[u].lo = mn;
        return u;
    }

    void q(int u, int pt, std::vector<int>& res) const {
        if (u < 0) return;
        if (pt < nds[u].mid) {
            // center-spanning intervals might contain pt
            for (int i : nds[u].M) if (vs[i].lo <= pt) res.push_back(i);
            // pt < mid, so recurse right (since left child has intervals < mid, but we need to check them too if pt >= their range... actually no, pt < mid and left child covers intervals < mid, so pt might be in left child's range too)
            // Actually: pt < mid means we need to check right subtree (pt could be >= child's mid) and also M intervals
            if (nds[u].rch >= 0) q(nds[u].rch, pt, res);
        } else {
            // pt >= mid
            for (int i : nds[u].M) if (vs[i].hi >= pt) res.push_back(i);
            if (nds[u].lch >= 0) q(nds[u].lch, pt, res);
        }
    }

public:
    void rebuild(const std::vector<Iv>& v) {
        for (auto& n : nds) { n.L.clear(); n.R.clear(); n.M.clear(); }
        nds.clear();
        vs = v;
        std::vector<int> pool(vs.size());
        for (size_t i = 0; i < vs.size(); i++) pool[i] = i;
        root = build(pool);
    }

    void insert(const Iv& iv) {
        vs.push_back(iv);
        rebuild(vs); // simple but O(n) - good enough for tests
    }

    std::vector<int> query(int pt) const {
        std::vector<int> res;
        q(root, pt, res);
        return res;
    }

    bool empty() const { return root < 0; }
};

// Actually the query logic above might be wrong. Let me think again.
// In an interval tree with node storing median mid:
//   L = intervals fully to the left (hi <= mid)
//   M = intervals spanning mid (lo <= mid <= hi)  
//   R = intervals fully to the right (lo > mid)
// Left subtree is built from L, right subtree from R.
//
// Query for point pt:
//   If pt < mid: M intervals with lo <= pt (since all M have hi >= mid > pt, we just need lo <= pt)
//               Also recurse into right subtree (R intervals all have lo > mid > pt... wait no, lo > mid means they don't contain pt if pt < mid)
//               Actually if pt < mid, R intervals have lo > mid > pt so they don't contain pt.
//               L intervals might contain pt. So recurse into left subtree.
//   If pt >= mid: M intervals with hi >= pt (since all M have lo <= mid <= pt, we just need hi >= pt)
//               L intervals have hi <= mid <= pt so they don't contain pt... wait hi <= mid <= pt, so hi <= pt, but we need hi >= pt, so only if hi == pt.
//               Actually L intervals have hi <= mid, and pt >= mid, so hi <= mid <= pt, so hi <= pt. They contain pt only if lo <= pt and hi >= pt. Since hi <= mid <= pt, hi >= pt means hi = pt = mid... edge case.
//               Hmm, this is getting confusing. Let me just store ALL intervals at each node and do a simpler approach.

// Let me just write the simplest correct thing:

struct Interval2 { int lo, hi; };

class IntTree {
    // Centered interval tree
    struct Node {
        int mid;
        int lo_bound; // minimum lo in subtree
        std::vector<int> spanning; // intervals where lo <= mid && hi >= mid
        Node* left;  // intervals with hi < mid
        Node* right; // intervals with lo > mid
        Node(int m) : mid(m), lo_bound(m), left(nullptr), right(nullptr) {}
    };
    Node* root;
    std::vector<Interval2> ivs; // storage

    // Actually, storing indices and rebuilding is easier. Let me just do a simple centered IT.

    // SIMPLEST APPROACH: just store intervals and use a balanced structure
    // For the test, even a naive approach works. But let me do it properly.

    // I'll use the approach where each node stores intervals directly.
    struct TNode {
        int mid;
        std::vector<int> spanning; // lo <= mid <= hi
        std::vector<int> left;    // hi < mid (fully left)
        std::vector<int> right;   // lo > mid (fully right)
        TNode* lch; TNode* rch;
        TNode(int m) : mid(m), lch(nullptr), rch(nullptr) {}
        ~TNode() { delete lch; delete rch; }
    };
    TNode* rt;
    std::vector<Interval2> store;

    TNode* buildTree(std::vector<int>& pool) {
        if (pool.empty()) return nullptr;
        std::vector<int> pts;
        for (int i : pool) { pts.push_back(store[i].lo); pts.push_back(store[i].hi); }
        std::sort(pts.begin(), pts.end());
        pts.erase(std::unique(pts.begin(), pts.end()), pts.end());
        int mid = pts[pts.size() / 2];
        TNode* nd = new TNode(mid);
        std::vector<int> lp, rp;
        for (int i : pool) {
            if (store[i].lo <= mid && store[i].hi >= mid) nd->spanning.push_back(i);
            else if (store[i].hi < mid) lp.push_back(i);
            else rp.push_back(i);
        }
        nd->lch = buildTree(lp);
        nd->rch = buildTree(rp);
        return nd;
    }

    void collect(TNode* nd, int pt, std::vector<int>& res) const {
        if (!nd) return;
        // Check spanning intervals
        for (int i : nd->spanning) {
            if (store[i].lo <= pt && store[i].hi >= pt) res.push_back(i);
        }
        if (pt < nd->mid) {
            // pt < mid: spanning intervals with lo <= pt (already checked hi >= mid > pt, need lo <= pt)
            // Actually already checked. Now: right subtree has intervals with lo > mid > pt, so they can't contain pt.
            // Left subtree has intervals with hi < mid. They might contain pt.
            collect(nd->lch, pt, res);
        } else {
            // pt >= mid: left subtree has intervals with hi < mid <= pt, so hi < pt, they can't contain pt.
            // Right subtree has intervals with lo > mid. They might contain pt.
            collect(nd->rch, pt, res);
        }
    }

public:
    IntTree() : rt(nullptr) {}
    ~IntTree() { delete rt; }

    void build(const std::vector<Interval2>& v) {
        delete rt; rt = nullptr;
        store = v;
        std::vector<int> pool(store.size());
        for (size_t i = 0; i < store.size(); i++) pool[i] = i;
        rt = buildTree(pool);
    }

    std::vector<int> query(int pt) const {
        std::vector<int> res;
        collect(rt, pt, res);
        return res;
    }

    bool empty() const { return rt == nullptr; }
};

int main() {
    // Test empty tree
    {
        IntTree t;
        assert(t.empty());
        auto r = t.query(5);
        assert(r.empty());
    }

    // Test basic overlaps
    {
        IntTree t;
        t.build({{1,10},{3,7},{8,12},{15,20}});
        assert(!t.empty());
        // pt=5 overlaps [1,10] and [3,7]
        auto r = t.query(5);
        assert(r.size() == 2);
        // pt=10 overlaps [1,10] and [8,12] (inclusive endpoints)
        r = t.query(10);
        assert(r.size() == 2);
        // pt=8 overlaps [1,10] and [8,12]
        r = t.query(8);
        assert(r.size() == 2);
        // pt=20 overlaps [15,20]
        r = t.query(20);
        assert(r.size() == 1);
        // pt=11 no overlap
        r = t.query(11);
        assert(r.empty());
    }

    // Test touching endpoints
    {
        IntTree t;
        t.build({{1,5},{5,10}});
        auto r = t.query(5);
        assert(r.size() == 2);
        r = t.query(4);
        assert(r.size() == 1);
        r = t.query(6);
        assert(r.size() == 1);
    }

    // Test with erase (rebuild without certain intervals)
    {
        IntTree t;
        std::vector<Interval2> ivs = {{1,10},{3,7},{8,12},{15,20}};
        t.build(ivs);
        // "erase" [3,7] by rebuilding without it
        std::vector<Interval2> ivs2 = {{1,10},{8,12},{15,20}};
        t.build(ivs2);
        auto r = t.query(5);
        assert(r.size() == 1); // only [1,10]
        r = t.query(9);
        assert(r.size() == 2); // [1,10] and [8,12]
    }

    return 0;
}
