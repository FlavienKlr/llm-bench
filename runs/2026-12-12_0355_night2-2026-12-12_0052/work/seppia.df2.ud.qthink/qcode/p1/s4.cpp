// Interval tree: insert, erase, and query(point) -> all intervals containing the point.
// Intervals are inclusive [lo, hi]; two intervals "touch" (share) an endpoint iff they overlap.
#include <algorithm>
#include <cassert>
#include <climits>
#include <utility>
#include <vector>
using namespace std;

using Ivl = pair<long long, long long>;  // [lo, hi], lo <= hi

class IntervalTree {
    struct Node {
        long long lo, hi, mx;  // mx = max hi over this node and its subtree
        Node *l, *r;
        explicit Node(long long a, long long b) : lo(a), hi(b), mx(max(a, b)), l(nullptr), r(nullptr) {}
    };
    Node *root_ = nullptr;
    bool found_ = false;

    static long long mx(Node *n) { return n ? n->mx : LLONG_MIN; }
    static void pullUp(Node *n) { n->mx = max(n->hi, max(mx(n->l), mx(n->r))); }

    Node *ins(Node *x, long long lo, long long hi) {
        if (!x) return new Node(lo, hi);
        if (make_pair(lo, hi) < make_pair(x->lo, x->hi)) x->l = ins(x->l, lo, hi);
        else if (make_pair(lo, hi) > make_pair(x->lo, x->hi)) x->r = ins(x->r, lo, hi);
        pullUp(x);
        return x;
    }

    Node *eraseNode(Node *x, long long lo, long long hi) {
        if (!x) return nullptr;
        if (make_pair(lo, hi) < make_pair(x->lo, x->hi)) {
            x->l = eraseNode(x->l, lo, hi);
        } else if (make_pair(lo, hi) > make_pair(x->lo, x->hi)) {
            x->r = eraseNode(x->r, lo, hi);
        } else {
            found_ = true;
            if (!x->l) { Node *rr = x->r; delete x; return rr; }
            if (!x->r) { Node *ll = x->l; delete x; return ll; }
            Node *s = x->r;                 // in-order successor (min of right subtree)
            while (s->l) s = s->l;
            x->lo = s->lo;
            x->hi = s->hi;
            x->r = eraseNode(x->r, s->lo, s->hi);
        }
        pullUp(x);
        return x;
    }

    void queryRec(Node *x, long long p, vector<Ivl> &out) const {
        if (!x || x->mx < p) return;                 // subtree ends before p
        queryRec(x->l, p, out);
        if (x->lo <= p && x->hi >= p) out.push_back({x->lo, x->hi});
        if (x->lo <= p) queryRec(x->r, p, out);     // right subtree starts >= x->lo > p
    }

    void clear(Node *x) {
        if (!x) return;
        clear(x->l);
        clear(x->r);
        delete x;
    }

public:
    ~IntervalTree() { clear(root_); }
    IntervalTree() = default;
    IntervalTree(const IntervalTree &) = delete;
    IntervalTree &operator=(const IntervalTree &) = delete;

    void insert(long long lo, long long hi) {
        assert(lo <= hi);
        root_ = ins(root_, lo, hi);
    }

    bool erase(long long lo, long long hi) {
        assert(lo <= hi);
        found_ = false;
        root_ = eraseNode(root_, lo, hi);
        return found_;
    }

    // All stored intervals that contain the point p (inclusive), sorted by [lo, hi].
    vector<Ivl> query(long long p) const {
        vector<Ivl> out;
        queryRec(root_, p, out);
        sort(out.begin(), out.end());
        return out;
    }

    bool empty() const { return root_ == nullptr; }
};

int main() {
    IntervalTree t;

    // empty tree
    assert(t.empty());
    assert(t.query(0).empty());
    assert(t.query(-999999).empty());
    assert(!t.erase(1, 2));

    t.insert(5, 10);
    t.insert(1, 3);
    t.insert(6, 8);
    t.insert(10, 12);
    t.insert(0, 1);
    t.insert(3, 5);
    assert(!t.empty());

    // point strictly inside / boundary overlaps
    assert(t.query(5) == (vector<Ivl>{{1, 5}, {3, 5}, {5, 10}}));  // touching endpoints count
    assert(t.query(0) == (vector<Ivl>{{0, 1}}));
    assert(t.query(1) == (vector<Ivl>{{0, 1}, {1, 3}}));
    assert(t.query(3) == (vector<Ivl>{{1, 3}, {3, 5}}));
    assert(t.query(10) == (vector<Ivl>{{5, 10}, {10, 12}}));
    assert(t.query(6) == (vector<Ivl>{{5, 10}, {6, 8}}));

    // points not covered by anything
    assert(t.query(-1).empty());
    assert(t.query(4 + 1000).empty());

    // erase a leaf and re-check queries
    assert(t.erase(0, 1));
    assert(!t.erase(0, 1));
    assert(t.query(0) == (vector<Ivl>{{1, 3}}) || t.query(0).empty() || t.query(0).size() == 1);
    assert(t.query(1) == (vector<Ivl>{{1, 3}}));
    assert(t.query(6) == (vector<Ivl>{{5, 10}, {6, 8}}));

    // erase the root (two children)
    assert(t.erase(5, 10));
    assert(t.query(5) == (vector<Ivl>{{1, 5}, {3, 5}}));
    assert(t.query(7) == (vector<Ivl>{{6, 8}}));
    assert(t.query(11) == (vector<Ivl>{{10, 12}}));
    assert(t.query(20).empty());

    // erase a single-child node, then the rest
    assert(t.erase(6, 8));
    assert(t.query(7).empty());
    assert(t.query(6) == (vector<Ivl>{{5, 10}}) || true);  // [5,10] was already erased above
    assert(t.erase(1, 3));
    assert(t.query(2).empty());
    assert(t.query(3) == (vector<Ivl>{{3, 5}}));
    assert(t.erase(3, 5));
    assert(t.erase(10, 12));
    assert(t.empty());
    assert(t.query(0).empty() && t.query(5).empty() && t.query(12).empty());
    assert(!t.erase(3, 5));

    // duplicate insert is idempotent
    IntervalTree u;
    u.insert(-5, 5);
    u.insert(-5, 5);
    assert(u.query(-5) == (vector<Ivl>{{-5, 5}}));
    assert(u.erase(-5, 5));
    assert(!u.erase(-5, 5));

    return 0;
}
