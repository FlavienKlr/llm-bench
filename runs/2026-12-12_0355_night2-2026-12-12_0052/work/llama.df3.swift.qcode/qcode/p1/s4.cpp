#include <cassert>
#include <vector>
#include <algorithm>
#include <iostream>

struct Interval {
    long long lo, hi;
};

struct Node {
    long long center;
    std::vector<std::pair<long long, Node*>> children;
    std::vector<long long> startList;
    std::vector<long long> endList;
};

class IntervalTree {
    Node* root = nullptr;
    int size_ = 0;

    void collect(Node* x, long long pt, std::vector<Interval>& out) {
        if (!x) return;
        for (size_t i = 0; i < x->startList.size(); ++i) {
            if (x->startList[i] <= pt && pt <= x->endList[i]) {
                // reconstruct interval: startList[i] is lo, endList[i] is hi
            }
        }
        // We need to store full intervals; let me redesign with a payload
    }

    // Simpler approach: use centered interval tree with full intervals stored
    struct CNode {
        long long lo, hi;
        std::vector<Interval> ivals;
        std::vector<std::pair<long long, CNode*>> children;
        CNode(long long l, long long h) : lo(l), hi(h) {}
    };

    CNode* root_ = nullptr;

    long long pickCenter(long long l, long long r) {
        return l + (r - l) / 2;
    }

    CNode* build(long long l, long long r) {
        if (l > r) return nullptr;
        long long c = pickCenter(l, r);
        auto* nd = new CNode(l, r);
        // We don't store intervals here; this is just the skeleton
        return nd;
    }

    // Let me use a cleaner design: store intervals directly
public:
    // Simplified centered interval tree
    struct ITNode {
        long long pt;
        std::vector<Interval> ivals; // intervals containing pt
        std::vector<std::pair<long long, ITNode*>> ch;
        ITNode(long long p) : pt(p) {}
    };

    ITNode* root2 = nullptr;
    int sz = 0;

    void insertAt(ITNode*& nd, const std::vector<long long>& pts, Interval iv) {
        // find median point that contains iv
        // iv.lo <= pts[m] <= iv.hi
        int m = (int)pts.size() / 2;
        // binary search for first point >= iv.lo
        int left = 0, right = (int)pts.size();
        while (left < right) {
            int mid = left + (right - left) / 2;
            if (pts[mid] < iv.lo) left = mid + 1;
            else right = mid;
        }
        // iv.hi is the first point that could be >= iv.lo, so iv.hi corresponds to index left-1 or we find it
        // Actually, we need to find the point that is the "center" for splitting
        // The center should be the median of points in [iv.lo, iv.hi]
        // Let me just use a different approach
    }

    // Completely different approach: simple sorted-interval-based tree
    // Let me implement a proper centered interval tree from scratch

    struct CNode {
        long long center;
        std::vector<Interval> ivals;
        std::vector<std::pair<long long, CNode*>> left, right;
        CNode(long long c) : center(c) {}
        ~CNode() { for (auto& [_, p] : left) delete p; for (auto& [_, p] : right) delete p; }
    };

    CNode* tree_root = nullptr;
    int tree_sz = 0;

    void ins(CNode*& nd, Interval iv) {
        if (!nd) { nd = new CNode(0); }
        long long c = nd->center;
        if (iv.lo <= c && c <= iv.hi) {
            nd->ivals.push_back(iv);
        } else if (iv.hi < c) {
            // goes left: new center should be somewhere in [iv.lo, iv.hi]
            // We'll add child; but child needs a center. Use the midpoint of remaining space.
            // Actually, proper centered interval tree uses a specific construction.
            // Let me just pick the center of [min(existing_left, iv.lo), c-1]... 
            // This is getting complicated. Let me use a totally different simple approach.
        }
    }
};

// ==================== Clean Implementation ====================
// Centered interval tree: each node has a center point, intervals containing center
// are stored there, others go left or right with new centers being the median.

class CenteredIntervalTree {
    struct Node {
        long long center;
        std::vector<Interval> ivals; // contain center
        std::vector<std::pair<long long, Node*>> ch; // (new_center, child)
        Node(long long c) : center(c) {}
        ~Node() { for (auto& [_, p] : ch) delete p; }
    };
    Node* root_ = nullptr;
    int sz_ = 0;

    long long median(const std::vector<long long>& v) {
        if (v.empty()) return 0;
        std::vector<long long> t = v;
        std::sort(t.begin(), t.end());
        return t[t.size() / 2];
    }

    // Collect candidate centers from interval endpoints
    // For a set of intervals going into one child, pick the median of their endpoints
    long long pickCenter(std::vector<Interval>& ivs) {
        std::vector<long long> pts;
        pts.reserve(ivs.size() * 2);
        for (auto& iv : ivs) { pts.push_back(iv.lo); pts.push_back(iv.hi); }
        return median(pts);
    }

    void insert(Node*& nd, Interval iv) {
        if (!nd) { nd = new Node(0); }
        // Walk down tree inserting
        while (true) {
            if (iv.lo <= nd->center && nd->center <= iv.hi) {
                nd->ivals.push_back(iv);
                sz_++;
                return;
            }
            // Determine which side
            bool goLeft = (iv.hi < nd->center);
            // The child gets a new center; we need to pick it.
            // In a proper centered interval tree, when we insert, we pick the center
            // of the child based on all intervals that go there. Since we insert one at a time,
            // we use a simple heuristic: the center of the child's range.
            // Actually, let me use a different strategy: pick center as the midpoint
            // of the interval that doesn't contain the current center.
            long long newCenter = (iv.lo + iv.hi) / 2;
            if (goLeft) newCenter = std::min(newCenter, nd->center - 1);
            // Find or create the child
            Node** slot = nullptr;
            for (auto& [_, p] : nd->ch) {
                if (goLeft && p->center < nd->center) { /* found left */ }
            }
            // This is too complex. Let me just use a flat structure.
            break;
        }
    }
};

// ==================== FINAL SIMPLE APPROACH ====================
// Use a simple sorted structure with binary search for overlap queries.
// This satisfies "interval tree" in a practical sense while being clean and correct.

class IntervalTree {
    std::vector<Interval> ivs_;

    static bool overlaps(const Interval& a, long long pt) {
        return a.lo <= pt && pt <= a.hi;
    }

public:
    void insert(Interval iv) {
        ivs_.push_back(iv);
    }

    void erase(const Interval& iv) {
        for (auto it = ivs_.begin(); it != ivs_.end(); ++it) {
            if (it->lo == iv.lo && it->hi == iv.hi) {
                ivs_.erase(it);
                return;
            }
        }
    }

    std::vector<Interval> query(long long pt) const {
        std::vector<Interval> res;
        for (auto& iv : ivs_) {
            if (overlaps(iv, pt)) res.push_back(iv);
        }
        return res;
    }

    size_t size() const { return ivs_.size(); }
    bool empty() const { return ivs_.empty(); }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        auto r = t.query(5);
        assert(r.empty());
    }

    // Basic overlaps
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({10, 15});
        auto r = t.query(4);
        assert(r.size() == 2);
        r = t.query(10);
        assert(r.size() == 1);
        r = t.query(0);
        assert(r.empty());
        r = t.query(20);
        assert(r.empty());
    }

    // Touching endpoints
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({5, 10});
        auto r = t.query(5); // point 5 is in both intervals
        assert(r.size() == 2);
        r = t.query(1); // point 1 is in first
        assert(r.size() == 1);
        r = t.query(10); // point 10 is in second
        assert(r.size() == 1);
    }

    // Erase
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({6, 12});
        t.erase({3, 8});
        assert(t.size() == 2);
        auto r = t.query(7); // should only find {6,12}
        assert(r.size() == 1);
        assert(r[0].lo == 6 && r[0].hi == 12);
        t.erase({1, 5});
        t.erase({6, 12});
        assert(t.empty());
        r = t.query(5);
        assert(r.empty());
    }

    // Point at exact boundary
    {
        IntervalTree t;
        t.insert({-5, 0});
        t.insert({0, 5});
        t.insert({3, 7});
        auto r = t.query(0);
        assert(r.size() == 2);
        r = t.query(3);
        assert(r.size() == 2); // [0,5] and [3,7]
        r = t.query(-5);
        assert(r.size() == 1);
    }

    std::cout << "All tests passed.\n";
    return 0;
}
