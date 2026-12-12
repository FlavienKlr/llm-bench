#include <cassert>
#include <vector>
#include <algorithm>
using namespace std;

struct Interval { int lo, hi; };

static bool ivLess(const Interval& a, const Interval& b) {
    return a.lo < b.lo || (a.lo == b.lo && a.hi < b.hi);
}

struct Node {
    Interval iv;
    int maxEnd;          // max hi over this subtree
    Node *l, *r;
    explicit Node(const Interval& i) : iv(i), maxEnd(i.hi), l(nullptr), r(nullptr) {}
};

class IntervalTree {
    Node* root = nullptr;

    static void pull(Node* n) {
        n->maxEnd = n->iv.hi;
        if (n->l) n->maxEnd = max(n->maxEnd, n->l->maxEnd);
        if (n->r) n->maxEnd = max(n->maxEnd, n->r->maxEnd);
    }

    Node* insertRec(Node* x, const Interval& iv) {
        if (!x) return new Node(iv);
        if (ivLess(iv, x->iv)) x->l = insertRec(x->l, iv);
        else                   x->r = insertRec(x->r, iv); // ties go right
        pull(x);
        return x;
    }

    Node* eraseRec(Node* x, const Interval& iv, bool& removed) {
        if (!x) return nullptr;
        if (ivLess(iv, x->iv))      x->l = eraseRec(x->l, iv, removed);
        else if (ivLess(x->iv, iv)) x->r = eraseRec(x->r, iv, removed);
        else {
            removed = true;
            if (!x->l) { Node* n = x->r; delete x; return n; }
            if (!x->r) { Node* n = x->l; delete x; return n; }
            Node* s = x->r;
            while (s->l) s = s->l;          // in-order successor
            x->iv = s->iv;
            x->r = eraseRec(x->r, s->iv, removed);
        }
        pull(x);
        return x;
    }

    void queryRec(const Node* x, int p, vector<Interval>& out) const {
        if (!x || x->maxEnd < p) return;     // no hi >= p in subtree
        queryRec(x->l, p, out);
        if (x->iv.lo <= p && p <= x->iv.hi) out.push_back(x->iv);
        queryRec(x->r, p, out);
    }

    void clear(Node* x) {
        if (!x) return;
        clear(x->l); clear(x->r); delete x;
    }

public:
    ~IntervalTree() { clear(root); }

    void insert(const Interval& iv) { root = insertRec(root, iv); }

    bool erase(const Interval& iv) {
        bool removed = false;
        root = eraseRec(root, iv, removed);
        return removed;
    }

    // every interval [lo,hi] with lo <= p <= hi
    vector<Interval> query(int p) const {
        vector<Interval> out;
        queryRec(root, p, out);
        sort(out.begin(), out.end(), [](const Interval& a, const Interval& b) {
            return a.lo < b.lo;
        });
        return out;
    }

    bool empty() const { return root == nullptr; }
};

static bool contains(const vector<Interval>& v, Interval a) {
    return any_of(v.begin(), v.end(), [&](const Interval& b) {
        return b.lo == a.lo && b.hi == a.hi;
    });
}

int main() {
    // empty tree
    IntervalTree t;
    assert(t.empty());
    assert(t.query(5).empty());
    assert(!t.erase({1, 1}));

    t.insert({1, 5});
    t.insert({2, 10});
    t.insert({6, 8});
    t.insert({12, 15});
    assert(!t.empty());

    // overlaps
    auto q7 = t.query(7);
    assert(q7.size() == 2);
    assert(contains(q7, {6, 8}) && contains(q7, {2, 10}));

    auto q3 = t.query(3);
    assert(q3.size() == 2);
    assert(contains(q3, {1, 5}) && contains(q3, {2, 10}));

    // no overlap
    assert(t.query(11).empty());
    assert(t.query(0).empty());
    assert(t.query(100).empty());

    // touching endpoints are inclusive
    auto q5 = t.query(5);
    assert(contains(q5, {1, 5}));
    auto q6 = t.query(6);
    assert(contains(q6, {6, 8}));
    assert(!contains(q6, {1, 5}));

    // erase an existing interval
    assert(t.erase({2, 10}));
    auto q3b = t.query(3);
    assert(q3b.size() == 1);
    assert(contains(q3b, {1, 5}));
    assert(!contains(t.query(7), {2, 10}));

    // erase a missing interval
    assert(!t.erase({99, 100}));

    // erase everything, tree becomes empty
    assert(t.erase({1, 5}));
    assert(t.erase({6, 8}));
    assert(t.erase({12, 15}));
    assert(t.empty());
    assert(t.query(5).empty());

    return 0;
}
