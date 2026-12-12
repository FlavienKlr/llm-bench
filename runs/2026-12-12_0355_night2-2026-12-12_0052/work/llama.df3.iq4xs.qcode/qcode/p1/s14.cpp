#include <algorithm>
#include <cassert>
#include <vector>
#include <iostream>

struct Interval {
    int lo, hi;
};

class IntervalTree {
    struct Node {
        int lo, hi, maxHi;
        int leftIdx = -1, rightIdx = -1;
    };

    std::vector<Node> nodes_;
    std::vector<Interval> intervals_;

    int newNode(const Interval& iv) {
        nodes_.push_back({iv.lo, iv.hi, iv.hi, -1, -1});
        return (int)nodes_.size() - 1;
    }

    void insertRec(int node, const Interval& iv, int depth) {
        if (node == -1) {
            nodes_[depth].child = newNode(iv);
            return;
        }
        // ... placeholder
    }
};

// Better approach: augmented BST keyed by interval start
class IntervalTree {
    struct Node {
        int lo, hi, maxHi;
        int left = -1, right = -1;
    };

    std::vector<Node> pool_;
    int root_ = -1;
    int size_ = 0;

    static int maxHi(int a, int b) { return std::max(a, b); }

    int alloc(const Interval& iv) {
        pool_.push_back({iv.lo, iv.hi, iv.hi, -1, -1});
        return (int)pool_.size() - 1;
    }

    void fix(int nd) {
        if (nd == -1) return;
        nodes_[nd].maxHi = pool_[nd].hi;
        if (pool_[nd].left != -1)
            pool_[nd].maxHi = maxHi(pool_[nd].maxHi, pool_[pool_[nd].left].maxHi);
        if (pool_[nd].right != -1)
            pool_[nd].maxHi = maxHi(pool_[nd].maxHi, pool_[pool_[nd].right].maxHi);
    }

    void insertRec(int parent, int nd, const Interval& iv) {
        if (nd == -1) { root_ = alloc(iv); size_++; return; }
        if (iv.lo <= pool_[nd].lo) {
            if (pool_[nd].left == -1) { pool_[nd].left = alloc(iv); size_++; }
            else insertRec(nd, pool_[nd].left, iv);
        } else {
            if (pool_[nd].right == -1) { pool_[nd].right = alloc(iv); size_++; }
            else insertRec(nd, pool_[nd].right, iv);
        }
        fix(nd);
    }

    // Find node with given interval (or matching lo,hi), return its index
    int find(int nd, int lo, int hi) {
        if (nd == -1) return -1;
        if (pool_[nd].lo == lo && pool_[nd].hi == hi) return nd;
        int leftRes = find(pool_[nd].left, lo, hi);
        if (leftRes != -1) return leftRes;
        return find(pool_[nd].right, lo, hi);
    }

    // Remove node 'target' from subtree rooted at 'parent'
    int removeRec(int parent, int target) {
        // ... remove logic
        return -1;
    }

    void collectOverlap(int nd, int pt, std::vector<Interval>& out) {
        if (nd == -1) return;
        if (pool_[nd].maxHi < pt) return; // all intervals in subtree end before pt
        if (pool_[nd].lo <= pt && pool_[nd].hi >= pt)
            out.push_back({pool_[nd].lo, pool_[nd].hi});
        collectOverlap(pool_[nd].left, pt, out);
        collectOverlap(pool_[nd].right, pt, out);
    }

    int nodes_[1]; // dummy - using pool_ directly
    // Let me rethink...
};
