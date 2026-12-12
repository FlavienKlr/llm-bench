#include <algorithm>
#include <cassert>
#include <vector>
#include <string>

using namespace std;

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const { return lo < o.lo || (lo == o.lo && hi < o.hi); }
};

// Augmented BST keyed by interval.lo, storing max hi in each subtree.
struct ITNode {
    Interval iv;
    int mx;
    ITNode* l;
    ITNode* r;
    ITNode(Interval i) : iv(i), mx(i.hi), l(nullptr), r(nullptr) {}
};

static int mxOf(ITNode* n) { return n ? n->mx : INT32_MIN; }

static void update(ITNode* n) {
    if (!n) return;
    n->mx = max({n->iv.hi, mxOf(n->l), mxOf(n->r)});
}

static ITNode* insertNode(ITNode* n, Interval iv) {
    if (!n) return new ITNode(iv);
    if (iv < n->iv) {
        n->l = insertNode(n->l, iv);
    } else {
        n->r = insertNode(n->r, iv);
    }
    update(n);
    return n;
}

// Find min-lo node in subtree (leftmost).
static ITNode* leftmost(ITNode* n) {
    while (n && n->l) n = n->l;
    return n;
}

static ITNode* deleteNode(ITNode* n, const Interval& iv) {
    if (!n) return nullptr;
    if (!(iv < n->iv) && !(n->iv < iv)) {
        // Match found
        if (!n->l) { auto r = n->r; delete n; return r; }
        if (!n->r) { auto l = n->l; delete n; return l; }
        // Two children: replace with in-order successor
        ITNode* succ = leftmost(n->r);
        n->iv = succ->iv;
        n->r = deleteNode(n->r, succ->iv);
    } else if (iv < n->iv) {
        n->l = deleteNode(n->l, iv);
    } else {
        n->r = deleteNode(n->r, iv);
    }
    update(n);
    return n;
}

static void collect(ITNode* n, int pt, vector<Interval>& out) {
    if (!n) return;
    if (mxOf(n) < pt) return; // entire subtree has hi < pt, prune
    collect(n->l, pt, out);
    if (n->iv.lo <= pt && n->iv.hi >= pt) out.push_back(n->iv);
    if (n->iv.lo > pt) return; // all right subtree los > pt, and need lo <= pt
    collect(n->r, pt, out);
}

struct IntervalTree {
    ITNode* root;
    IntervalTree() : root(nullptr) {}

    void insert(Interval iv) { root = insertNode(root, iv); }

    void erase(Interval iv) { root = deleteNode(root, iv); }

    vector<Interval> query(int pt) const {
        vector<Interval> res;
        collect(root, pt, res);
        return res;
    }
};

static bool contains(const vector<Interval>& v, Interval a) {
    for (auto& x : v) if (x.lo == a.lo && x.hi == a.hi) return true;
    return false;
}

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.query(0).empty());
        assert(t.query(5).empty());
    }

    // Basic overlaps
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({2, 8});
        t.insert({6, 10});
        t.insert({12, 15});

        // Point 3 overlaps {1,5} and {2,8}
        {
            auto q = t.query(3);
            assert(q.size() == 2);
            assert(contains(q, {1, 5}));
            assert(contains(q, {2, 8}));
        }
        // Point 7 overlaps {2,8} and {6,10}
        {
            auto q = t.query(7);
            assert(q.size() == 2);
            assert(contains(q, {2, 8}));
            assert(contains(q, {6, 10}));
        }
        // Point 12 overlaps {12,15} only
        {
            auto q = t.query(12);
            assert(q.size() == 1);
            assert(contains(q, {12, 15}));
        }
        // Point 0 overlaps nothing
        {
            auto q = t.query(0);
            assert(q.empty());
        }
        // Point 20 overlaps nothing
        {
            auto q = t.query(20);
            assert(q.empty());
        }

        // Touching endpoints: point 5 is endpoint of {1,5} and overlaps
        {
            auto q = t.query(5);
            assert(contains(q, {1, 5}));
            assert(contains(q, {2, 8}));
        }
        // Point 10 is endpoint of {6,10}
        {
            auto q = t.query(10);
            assert(contains(q, {6, 10}));
        }

        // Erase {2,8}
        t.erase({2, 8});
        {
            auto q = t.query(3);
            assert(q.size() == 1);
            assert(contains(q, {1, 5}));
        }
        {
            auto q = t.query(7);
            assert(q.size() == 1);
            assert(contains(q, {6, 10}));
        }
        {
            auto q = t.query(12);
            assert(q.size() == 1);
            assert(contains(q, {12, 15}));
        }

        // Erase remaining
        t.erase({1, 5});
        t.erase({6, 10});
        t.erase({12, 15});
        assert(t.query(3).empty());
        assert(t.query(7).empty());
        assert(t.query(13).empty());
    }

    // Single interval
    {
        IntervalTree t;
        t.insert({3, 7});
        { auto q = t.query(3); assert(q.size() == 1); }
        { auto q = t.query(5); assert(q.size() == 1); }
        { auto q = t.query(7); assert(q.size() == 1); }
        { auto q = t.query(2); assert(q.empty()); }
        { auto q = t.query(8); assert(q.empty()); }
        t.erase({3, 7});
        assert(t.query(5).empty());
    }

    // Duplicate intervals
    {
        IntervalTree t;
        t.insert({2, 4});
        t.insert({2, 4});
        { auto q = t.query(3); assert(q.size() == 2); }
        t.erase({2, 4});
        { auto q = t.query(3); assert(q.size() == 1); }
    }

    return 0;
}
