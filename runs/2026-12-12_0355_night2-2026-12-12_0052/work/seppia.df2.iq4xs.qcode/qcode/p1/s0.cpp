#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>

struct Interval {
    int lo, hi;
};

bool overlap(const Interval& a, const Interval& b) {
    return a.lo <= b.hi && b.lo <= a.hi;
}

struct Node {
    int center;
    std::vector<Interval> left, right;
    std::vector<Node*> children;
};

class IntervalTree {
    Node* root;
    int n;
    static constexpr int THRESH = 8;

    std::vector<Interval> partition(std::vector<Interval> ivs, int c) {
        std::vector<Interval> L, R;
        for (auto& iv : ivs)
            (iv.hi < c ? L : iv.lo <= c ? std::vector<Interval>{iv} : R).push_back(iv);
        // fix: handle the containing case
        L.clear(); R.clear();
        for (auto& iv : ivs) {
            if (iv.hi < c) L.push_back(iv);
            else if (iv.lo > c) R.push_back(iv);
        }
        return (L.size() < R.size() ? (void)0, L : R);
    }

    static int median(std::vector<int> v) {
        auto m = v.size() / 2;
        std::nth_element(v.begin(), v.begin() + m, v.end());
        return v[m];
    }

    void build() {
        std::vector<int> centers;
        for (auto& iv : allIntervals) { centers.push_back(iv.lo); centers.push_back(iv.hi); }
        int c = median(centers);
        // split into containing, left, right
        std::vector<Interval> L, R;
        for (auto& iv : allIntervals) {
            if (iv.hi < c) L.push_back(iv);
            else if (iv.lo > c) R.push_back(iv);
        }
        auto split = [&](std::vector<Interval> items) -> Node* {
            auto* nd = new Node();
            nd->center = c;
            if (items.empty()) return nd;
            // choose split axis for children
            int sc = c;
            if (items == L) {
                std::vector<int> pts;
                for (auto& iv : items) { pts.push_back(iv.lo); pts.push_back(iv.hi); }
                sc = median(pts);
            }
            std::vector<Interval> CL, CR;
            for (auto& iv : items) {
                if (iv.hi < sc) CL.push_back(iv);
                else if (iv.lo > sc) CR.push_back(iv);
                else nd->left.push_back(iv); // contains sc
            }
            if (!CL.empty()) { nd->center = sc; }
            // re-do: the node's center IS c for this level
            nd->center = c;
            nd->left.clear(); nd->right.clear();
            if (!CL.empty()) nd->children.push_back(buildSubtree(CL));
            if (!CR.empty()) nd->children.push_back(buildSubtree(CR));
            return nd;
        };
        root = buildSubtree(allIntervals);
    }

    Node* buildSubtree(std::vector<Interval> ivs) {
        if (ivs.empty()) return nullptr;
        if ((int)ivs.size() <= THRESH) {
            auto* nd = new Node();
            // compute center as median of endpoints
            std::vector<int> pts;
            for (auto& iv : ivs) { pts.push_back(iv.lo); pts.push_back(iv.hi); }
            nd->center = median(pts);
            for (auto& iv : ivs) {
                if (iv.hi < nd->center) nd->left.push_back(iv);
                else if (iv.lo > nd->center) nd->right.push_back(iv);
                else nd->left.push_back(iv); // stored in left (contains center)
            }
            return nd;
        }
        std::vector<int> pts;
        for (auto& iv : ivs) { pts.push_back(iv.lo); pts.push_back(iv.hi); }
        int c = median(pts);
        std::vector<Interval> L, R, mid;
        for (auto& iv : ivs) {
            if (iv.hi < c) L.push_back(iv);
            else if (iv.lo > c) R.push_back(iv);
            else mid.push_back(iv);
        }
        auto* nd = new Node();
        nd->center = c;
        nd->left = mid; // intervals containing center
        if (!L.empty()) nd->children.push_back(buildSubtree(L));
        if (!R.empty()) nd->children.push_back(buildSubtree(R));
        return nd;
    }

    void collect(int pt, Node* nd, std::vector<Interval>& out) const {
        if (!nd) return;
        for (auto& iv : nd->left)
            if (iv.lo <= pt && pt <= iv.hi) out.push_back(iv);
        if (nd->children.size() >= 2) {
            if (pt < nd->center && nd->children[0]) collect(pt, nd->children[0], out);
            if (pt > nd->center && nd->children[1]) collect(pt, nd->children[1], out);
        }
    }

    void removeNode(Node* nd) {
        if (!nd) return;
        for (auto* ch : nd->children) removeNode(ch);
        delete nd;
    }

    std::vector<Interval> allIntervals;
    bool rebuilt;

public:
    IntervalTree() : root(nullptr), n(0), rebuilt(true) {}
    ~IntervalTree() { removeNode(root); }

    void insert(int lo, int hi) {
        allIntervals.push_back({lo, hi});
        rebuilt = true;
    }

    void erase(int lo, int hi) {
        for (auto it = allIntervals.begin(); it != allIntervals.end(); ++it)
            if (it->lo == lo && it->hi == hi) { allIntervals.erase(it); rebuilt = true; return; }
    }

    std::vector<Interval> query(int pt) {
        if (rebuilt) { removeNode(root); root = buildSubtree(allIntervals); rebuilt = false; }
        std::vector<Interval> out;
        collect(pt, root, out);
        std::sort(out.begin(), out.end());
        out.erase(std::unique(out.begin(), out.end()), out.end());
        return out;
    }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.query(0).empty());
        assert(t.query(-100).empty());
    }

    // Basic overlaps
    {
        IntervalTree t;
        t.insert(1, 5);
        t.insert(3, 8);
        t.insert(10, 15);
        auto r = t.query(4);
        assert(r.size() == 2); // [1,5] and [3,8]
        r = t.query(10);
        assert(r.size() == 1);
        assert(r[0].lo == 10);
        r = t.query(100);
        assert(r.empty());
    }

    // Touching endpoints (inclusive)
    {
        IntervalTree t;
        t.insert(1, 4);
        t.insert(4, 7);
        t.insert(7, 10);
        auto r = t.query(4);
        assert(r.size() == 2); // [1,4] and [4,7] touch at 4
        r = t.query(7);
        assert(r.size() == 2);
        r = t.query(0);
        assert(r.empty());
        r = t.query(5);
        assert(r.size() == 1); // only [4,7]
    }

    // Erase
    {
        IntervalTree t;
        t.insert(1, 10);
        t.insert(5, 15);
        t.insert(20, 30);
        assert(t.query(5).size() == 2);
        t.erase(5, 15);
        auto r = t.query(5);
        assert(r.size() == 1);
        assert(r[0].lo == 1 && r[0].hi == 10);
        t.erase(1, 10);
        assert(t.query(5).empty());
        assert(t.query(25).size() == 1);
    }

    // Larger set for stress
    {
        IntervalTree t;
        for (int i = 0; i < 50; i++) t.insert(i * 2, i * 2 + 3);
        auto r = t.query(20);
        // intervals [18,21],[20,23],[22,25]... check [18,21],[20,23] overlap 20
        assert(r.size() >= 2);
        bool found = false;
        for (auto& iv : r) if (iv.lo == 20 && iv.hi == 23) found = true;
        assert(found);
    }

    std::cout << "All tests passed.\n";
    return 0;
}
