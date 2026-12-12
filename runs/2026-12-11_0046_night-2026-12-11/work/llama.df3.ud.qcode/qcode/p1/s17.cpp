#include <bits/stdc++.h>
#include <cassert>
using namespace std;

struct Interval {
    int lo, hi;
    int id;
    bool operator<(const Interval& o) const { return lo < o.lo; }
};

class IntervalTree {
    struct Node {
        int center;
        int lo, hi;
        vector<Interval> intervals;
        vector<int> centers;       // center of each child
        vector<vector<Interval>> childIntervals;
        vector<int> childLow;      // low of each child subtree
        vector<int> childHigh;     // high of each child subtree
        vector<int> children;
    };
    vector<Node> pool;
    int makeNode() {
        pool.push_back(Node{});
        return (int)pool.size() - 1;
    }

    // Build a subtree from given intervals, returns root index (-1 if empty)
    int build(vector<Interval>& ivs) {
        if (ivs.empty()) return -1;
        int nd = makeNode();
        // Find center point: median of interval endpoints
        vector<int> pts;
        for (auto& iv : ivs) { pts.push_back(iv.lo); pts.push_back(iv.hi); }
        sort(pts.begin(), pts.end());
        // Pick median
        pool[nd].center = pts[pts.size() / 2];
        pool[nd].lo = pool[nd].hi = pool[nd].center;

        vector<Interval> left, right;
        int center = pool[nd].center;
        for (auto& iv : ivs) {
            if (iv.hi < center) pool[nd].lo = min(pool[nd].lo, iv.lo);
            if (iv.lo > center) pool[nd].hi = max(pool[nd].hi, iv.hi);
        }
        // Recompute properly
        pool[nd].lo = numeric_limits<int>::max();
        pool[nd].hi = numeric_limits<int>::min();
        for (auto& iv : ivs) {
            if (iv.lo <= center && iv.hi >= center) {
                pool[nd].intervals.push_back(iv);
            } else if (iv.hi < center) {
                left.push_back(iv);
                pool[nd].lo = min(pool[nd].lo, iv.lo);
                pool[nd].hi = max(pool[nd].hi, iv.hi);
            } else {
                right.push_back(iv);
                pool[nd].lo = min(pool[nd].lo, iv.lo);
                pool[nd].hi = max(pool[nd].hi, iv.hi);
            }
        }
        if (pool[nd].lo == numeric_limits<int>::max()) {
            pool[nd].lo = pool[nd].hi = center;
        }

        int lc = build(left), rc = build(right);
        if (lc != -1) { pool[nd].children.push_back(lc); }
        if (rc != -1) { pool[nd].children.push_back(rc); }

        // Build child summaries
        for (int ci : pool[nd].children) {
            pool[nd].centers.push_back(pool[ci].center);
            pool[nd].childLow.push_back(pool[ci].lo);
            pool[nd].childHigh.push_back(pool[ci].hi);
        }
        return nd;
    }

    int root = -1;

    void query(int nd, int pt, vector<Interval>& out) {
        if (nd == -1) return;
        // Check intervals stored at this node
        for (auto& iv : pool[nd].intervals) {
            if (iv.lo <= pt && pt <= iv.hi) out.push_back(iv);
        }
        // Check children whose range might contain pt
        for (int i = 0; i < (int)pool[nd].children.size(); i++) {
            int c = pool[nd].children[i];
            if (pool[nd].centers[i] >= pool[nd].centers[0]) {
                // Just use range check
            }
            if (pt >= pool[nd].childLow[i] && pt <= pool[nd].childHigh[i]) {
                query(c, pt, out);
            }
        }
    }

public:
    IntervalTree() = default;
    IntervalTree(vector<Interval> ivs) { rebuild(move(ivs)); }

    void rebuild(vector<Interval> ivs) {
        pool.clear();
        pool.push_back(Node{}); // dummy at index 0
        sort(ivs.begin(), ivs.end());
        root = build(ivs);
    }

    void insert(Interval iv) {
        vector<Interval> all;
        collect(root, all);
        all.push_back(iv);
        rebuild(all);
    }

    bool erase(int id) {
        vector<Interval> all;
        collect(root, all);
        int sz = all.size();
        all.erase(remove_if(all.begin(), all.end(),
                  [&](const Interval& iv) { return iv.id == id; }), all.end());
        if ((int)all.size() == sz) return false;
        rebuild(all);
        return true;
    }

    vector<Interval> query(int pt) {
        vector<Interval> res;
        query(root, pt, res);
        return res;
    }

    bool empty() { return root == -1; }

private:
    void collect(int nd, vector<Interval>& out) {
        if (nd == -1) return;
        for (auto& iv : pool[nd].intervals) out.push_back(iv);
        for (int c : pool[nd].children) collect(c, out);
    }
};

int main() {
    // Empty tree
    IntervalTree t;
    assert(t.empty());
    assert(t.query(5).empty());
    assert(!t.erase(999));

    // Build tree with intervals: [1,4]id=0, [3,7]id=1, [8,10]id=2, [12,15]id=3
    vector<Interval> ivs = {{1,4,0},{3,7,1},{8,10,2},{12,15,3}};
    IntervalTree t2(ivs);
    assert(!t2.empty());

    // Overlap tests
    auto r = t2.query(2);   // should hit [1,4]
    assert(r.size() == 1 && r[0].id == 0);

    r = t2.query(4);        // endpoint: [1,4] and [3,7]
    assert(r.size() == 2);

    r = t2.query(5);        // [3,7]
    assert(r.size() == 1 && r[0].id == 1);

    r = t2.query(7);        // endpoint: [3,7]
    assert(r.size() == 1 && r[0].id == 1);

    r = t2.query(8);        // [8,10]
    assert(r.size() == 1 && r[0].id == 2);

    r = t2.query(9);        // [8,10]
    assert(r.size() == 1 && r[0].id == 2);

    r = t2.query(10);       // endpoint [8,10]
    assert(r.size() == 1 && r[0].id == 2);

    r = t2.query(13);       // [12,15]
    assert(r.size() == 1 && r[0].id == 3);

    // Gap: no overlap
    r = t2.query(11);
    assert(r.empty());

    r = t2.query(0);
    assert(r.empty());

    r = t2.query(100);
    assert(r.empty());

    // Touching endpoints (not overlapping)
    vector<Interval> touch = {{1,3,0},{3,5,1}};
    IntervalTree t3(touch);
    r = t3.query(3); // point 3 overlaps both (inclusive)
    assert(r.size() == 2);

    // Insert
    t2.insert({14, 20, 4});
    r = t2.query(15);
    assert(r.size() == 2); // [12,15] id=3 and [14,20] id=4

    r = t2.query(20);
    assert(r.size() == 1 && r[0].id == 4);

    // Erase
    assert(t2.erase(3));
    r = t2.query(13);
    assert(r.empty());
    r = t2.query(15);
    assert(r.size() == 1 && r[0].id == 4);

    // Erase nonexistent
    assert(!t2.erase(3));

    // Single interval tree
    IntervalTree t4({{5,5,0}});
    r = t4.query(5);
    assert(r.size() == 1 && r[0].id == 0);
    assert(t4.query(4).empty());
    assert(t4.query(6).empty());

    cout << "All tests passed." << endl;
    return 0;
}
