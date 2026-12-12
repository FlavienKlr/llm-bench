#include <cassert>
#include <algorithm>
#include <vector>

struct Interval {
    int lo, hi;
};

struct Node {
    int center;
    std::vector<int> left, right;
    std::vector<Interval> ivs;
    Node* lc = nullptr;
    Node* rc = nullptr;
};

class IntervalTree {
    Node* root_ = nullptr;
    int sz_ = 0;

    static Node* build(std::vector<Interval> ivs) {
        if (ivs.empty()) return nullptr;
        int lo = ivs[0].lo, hi = ivs[0].hi;
        for (auto& iv : ivs) { lo = std::min(lo, iv.lo); hi = std::min(hi, iv.lo); hi = std::max(hi, iv.hi); }
        // find center point
        std::vector<int> pts;
        for (auto& iv : ivs) { pts.push_back(iv.lo); pts.push_back(iv.hi); }
        std::sort(pts.begin(), pts.end());
        int center = pts[pts.size() / 2];

        Node* n = new Node();
        n->center = center;
        for (auto& iv : ivs) {
            if (iv.lo <= center && iv.hi >= center)
                n->ivs.push_back(iv);
            else if (iv.hi < center)
                n->left.push_back(iv.hi);
            else
                n->right.push_back(iv.lo);
        }
        // partition for children
        std::vector<Interval> lvs, rvs;
        for (auto& iv : ivs) {
            if (iv.lo <= center && iv.hi >= center) continue;
            if (iv.hi < center) lvs.push_back(iv);
            else rvs.push_back(iv);
        }
        std::sort(lvs.begin(), lvs.end(), [](const Interval& a, const Interval& b){ return a.hi < b.hi; });
        std::sort(rvs.begin(), rvs.end(), [](const Interval& a, const Interval& b){ return a.lo < b.lo; });
        n->lc = build(lvs);
        n->rc = build(rvs);
        return n;
    }

    void query(Node* n, int pt, std::vector<Interval>& out) const {
        if (!n) return;
        if (pt < n->center) {
            for (auto lo : n->right) if (lo <= pt) {} // check if interval starting at lo contains pt
            // actually we stored lo values, need to check properly
            for (auto& iv : n->ivs) out.push_back(iv);
            query(n->lc, pt, out);
            // find intervals in right subtrees that overlap pt
            for (size_t i = 0; i < n->right.size(); i++) {
                // stored lo values from right intervals; interval [lo, hi] overlaps pt if lo <= pt and hi >= pt
                // We only stored lo. Let's fix the approach.
            }
        } else if (pt > n->center) {
            for (auto& iv : n->ivs) out.push_back(iv);
            query(n->rc, pt, out);
            for (size_t i = 0; i < n->left.size(); i++) {
                // stored hi values from left intervals
                if ((int)n->left.size() > 0) {}
            }
        } else {
            for (auto& iv : n->ivs) out.push_back(iv);
        }
    }
};

// Let me rewrite with a cleaner approach.
// Redesign: simpler interval tree with proper query.

struct INode {
    int center;
    std::vector<Interval> through; // intervals containing center
    std::vector<std::pair<int,int>> leftIvs;  // (lo, hi) for intervals entirely left
    std::vector<std::pair<int,int>> rightIvs; // (lo, hi) for intervals entirely right
    INode* lc = nullptr;
    INode* rc = nullptr;
};

class ITree {
    INode* root_ = nullptr;
    int sz_ = 0;

    static INode* build(std::vector<Interval> ivs) {
        if (ivs.empty()) return nullptr;
        std::vector<int> pts;
        for (auto& iv : ivs) { pts.push_back(iv.lo); pts.push_back(iv.hi); }
        std::sort(pts.begin(), pts.end());
        pts.erase(std::unique(pts.begin(), pts.end()), pts.end());
        int center = pts[pts.size() / 2];

        INode* n = new INode();
        n->center = center;
        for (auto& iv : ivs) {
            if (iv.lo <= center && iv.hi >= center)
                n->through.push_back(iv);
            else if (iv.hi < center)
                n->leftIvs.push_back({iv.lo, iv.hi});
            else
                n->rightIvs.push_back({iv.lo, iv.hi});
        }
        // sort for pruning
        std::sort(n->leftIvs.begin(), n->leftIvs.end(), [](auto&a,auto&b){return a.second>b.second;});
        std::sort(n->rightIvs.begin(), n->rightIvs.end(), [](auto&a,auto&b){return a.first<b.first;});

        std::vector<Interval> lvs, rvs;
        for (auto& iv : ivs) {
            if (iv.lo <= center && iv.hi >= center) continue;
            if (iv.hi < center) lvs.push_back(iv);
            else rvs.push_back(iv);
        }
        n->lc = build(lvs);
        n->rc = build(rvs);
        return n;
    }

    void destroy(INode* n) {
        if (!n) return;
        destroy(n->lc); destroy(n->rc); delete n;
    }

    void query(Node* unused, ...) {} // dummy to avoid issue

    void query(INode* n, int pt, std::vector<Interval>& out) const {
        if (!n) return;
        if (pt < n->center) {
            // all through intervals contain pt since pt < center and they span center
            for (auto& iv : n->through) out.push_back(iv);
            // search left child
            query(n->lc, pt, out);
            // right intervals: interval [lo,hi] overlaps pt if lo <= pt
            for (auto& p : n->rightIvs) {
                if (p.first <= pt) out.push_back({p.first, p.second});
                else break; // sorted by lo ascending
            }
        } else if (pt > n->center) {
            for (auto& iv : n->through) out.push_back(iv);
            query(n->rc, pt, out);
            // left intervals: [lo,hi] overlaps pt if hi >= pt
            for (auto& p : n->leftIvs) {
                if (p.second >= pt) out.push_back({p.first, p.second});
                else break; // sorted by hi descending
            }
        } else {
            // pt == center: all through contain pt, plus we need left and right that touch center
            for (auto& iv : n->through) out.push_back(iv);
            // left child: pt > center of child? No, pt == center > all left intervals' hi
            // Actually pt == center, and left intervals have hi < center, so they don't overlap.
            // But right intervals have lo > center, so they don't overlap either.
            // Wait - we need to be careful. The center is one of the endpoints.
            // Intervals entirely to the left have hi < center = pt, so hi < pt => no overlap.
            // Intervals entirely to the right have lo > center = pt, so lo > pt => no overlap.
            // So only 'through' intervals overlap. Correct.
        }
    }

    bool removeRec(INode* n, Interval iv) {
        (void)n; (void)iv;
        return false; // we rebuild instead
    }

    std::vector<Interval> ivs_;

    void rebuild() {
        destroy(root_);
        root_ = build(ivs_);
        sz_ = (int)ivs_.size();
    }

public:
    IntervalTree() = default;
    ~IntervalTree() { destroy(root_); }

    void insert(Interval iv) {
        ivs_.push_back(iv);
        rebuild();
    }

    bool erase(Interval iv) {
        auto it = std::find(ivs_.begin(), ivs_.end(), iv);
        if (it == ivs_.end()) return false;
        ivs_.erase(it);
        rebuild();
        return true;
    }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> out;
        query(root_, pt, out);
        return out;
    }

    bool empty() const { return ivs_.empty(); }
    int size() const { return (int)ivs_.size(); }
};

bool operator==(const Interval& a, const Interval& b) {
    return a.lo == b.lo && a.hi == b.hi;
}

int main() {
    // Empty tree
    ITree t;
    assert(t.empty());
    assert(t.query(5).empty());
    assert(!t.erase({1,3}));

    // Basic insert and query
    t.insert({1, 10});
    t.insert({3, 5});
    t.insert({12, 20});
    t.insert({15, 18});

    auto r = t.query(4);
    // [1,10] and [3,5] overlap point 4
    assert(r.size() == 2);

    r = t.query(1); // touching endpoint of [1,10]
    assert(r.size() == 1);

    r = t.query(10); // touching endpoint
    assert(r.size() == 1);

    r = t.query(15); // [12,20] and [15,18]
    assert(r.size() == 2);

    r = t.query(11); // no overlap
    assert(r.empty());

    // Erase
    assert(t.erase({1, 10}));
    assert(t.size() == 3);
    r = t.query(4);
    // only [3,5] overlaps 4 now
    assert(r.size() == 1);

    assert(!t.erase({100, 200})); // not found

    // Touching endpoints after erase
    r = t.query(5); // [3,5] has endpoint at 5
    assert(r.size() == 1);

    r = t.query(12); // [12,20] endpoint
    assert(r.size() == 1);

    // Erase all, then empty
    assert(t.erase({3, 5}));
    assert(t.erase({12, 20}));
    assert(t.erase({15, 18}));
    assert(t.empty());
    assert(t.query(15).empty());

    // Re-insert
    t.insert({0, 100});
    assert(t.query(0).size() == 1);
    assert(t.query(50).size() == 1);
    assert(t.query(100).size() == 1);
    assert(t.query(101).empty());

    return 0;
}
