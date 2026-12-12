#include <cassert>
#include <iostream>
#include <vector>
#include <algorithm>
#include <memory>
#include <limits>
using namespace std;

struct Interval {
    int lo, hi;
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

static bool lessI(const Interval& a, const Interval& b) {
    return a.lo != b.lo ? a.lo < b.lo : a.hi < b.hi;
}

struct Node {
    int center = 0;
    int maxHi = numeric_limits<int>::min();
    vector<Interval> mid;              // intervals containing `center`
    unique_ptr<Node> left, right;
};

class IntervalTree {
    unique_ptr<Node> root;

    static int midp(int a, int b) { return a + (b - a) / 2; }

    void insertRec(unique_ptr<Node>& x, Interval it) {
        if (!x) {
            x.reset(new Node());
            x->center = midp(it.lo, it.hi);
            x->maxHi = it.hi;
            x->mid.push_back(it);
            return;
        }
        if (it.lo <= x->center && x->center <= it.hi) {   // contains center
            x->mid.push_back(it);
            if (it.hi > x->maxHi) x->maxHi = it.hi;
        } else if (it.hi < x->center) {
            insertRec(x->left, it);
        } else {
            insertRec(x->right, it);
        }
    }

    static void recomputeMax(Node* x) {
        int m = numeric_limits<int>::min();
        for (const auto& it : x->mid) if (it.hi > m) m = it.hi;
        if (x->left)  m = max(m, x->left->maxHi);
        if (x->right) m = max(m, x->right->maxHi);
        x->maxHi = m;
    }

    bool eraseRec(Node* x, Interval it) {
        if (!x) return false;
        bool found = false;
        if (it.lo <= x->center && x->center <= it.hi) {
            auto& v = x->mid;
            for (auto vit = v.begin(); vit != v.end(); ++vit)
                if (*vit == it) { v.erase(vit); found = true; break; }
        } else if (it.hi < x->center) {
            found = eraseRec(x->left.get(), it);
        } else {
            found = eraseRec(x->right.get(), it);
        }
        if (found) recomputeMax(x);
        return found;
    }

    void queryRec(const Node* x, int p, vector<Interval>& out) const {
        if (!x || x->maxHi < p) return;                 // no interval reaches p
        if (p == x->center) {                           // every stored interval covers p
            for (const auto& it : x->mid) out.push_back(it);
            return;
        }
        if (p < x->center) {
            for (const auto& it : x->mid) if (it.lo <= p) out.push_back(it);
            queryRec(x->left.get(), p, out);
        } else {
            for (const auto& it : x->mid) if (it.hi >= p) out.push_back(it);
            queryRec(x->right.get(), p, out);
        }
    }

public:
    void insert(Interval it) { insertRec(root, it); }
    bool erase(Interval it) { return eraseRec(root.get(), it); }
    vector<Interval> query(int p) const {
        vector<Interval> out;
        queryRec(root.get(), p, out);
        return out;
    }
};

int main() {
    // Empty tree.
    {
        IntervalTree t;
        assert(t.query(5).empty());
        assert(!t.erase({1, 2}));
    }

    // Overlaps and touching endpoints, plus erase.
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({5, 9});
        t.insert({10, 12});
        t.insert({12, 15});
        t.insert({3, 4});

        auto q = t.query(5);                       // touches both [1,5] and [5,9]
        sort(q.begin(), q.end(), lessI);
        assert(q.size() == 2);
        assert(q[0] == Interval{1, 5});
        assert(q[1] == Interval{5, 9});

        auto q2 = t.query(4);                      // inside [1,5] and [3,4]
        sort(q2.begin(), q2.end(), lessI);
        assert(q2.size() == 2);
        assert(q2[0] == Interval{1, 5});
        assert(q2[1] == Interval{3, 4});

        assert(t.query(11).size() == 1);           // [10,12]
        assert(t.query(0).empty());                // before everything
        assert(t.query(20).empty());               // after everything

        assert(t.erase({1, 5}));
        auto q3 = t.query(5);                      // only [5,9] remains touching 5
        assert(q3.size() == 1 && q3[0] == Interval{5, 9});
        assert(t.erase({3, 4}));
        assert(t.query(4).empty());
        assert(!t.erase({1, 5}));                  // already gone
    }

    // Degenerate (point) intervals and duplicates.
    {
        IntervalTree t;
        t.insert({7, 7});
        t.insert({7, 7});
        assert(t.query(7).size() == 2);
        assert(t.erase({7, 7}));
        assert(t.query(7).size() == 1);
        assert(t.query(6).empty());
        assert(t.query(8).empty());
    }

    // Mixed set: verify counts then erase a central interval.
    {
        IntervalTree t;
        vector<Interval> data = {{2,6},{1,3},{7,9},{4,4},{0,10},{3,5},{8,20},{15,16}};
        for (auto d : data) t.insert(d);

        assert(t.query(4).size() == 4);   // {2,6},{4,4},{0,10},{3,5}
        assert(t.query(8).size() == 3);   // {0,10},{7,9},{8,20}
        assert(t.query(0).size() == 1);   // {0,10}
        assert(t.query(16).size() == 2);  // {8,20},{15,16}

        assert(t.erase({0, 10}));
        assert(t.query(4).size() == 3);
        assert(t.query(0).empty());
    }

    cout << "All tests passed.\n";
    return 0;
}
