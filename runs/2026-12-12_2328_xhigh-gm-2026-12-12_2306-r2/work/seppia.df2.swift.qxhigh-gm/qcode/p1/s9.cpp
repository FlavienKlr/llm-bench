#include <algorithm>
#include <cassert>
#include <climits>
#include <utility>
#include <vector>

// Interval tree (augmented BST keyed by interval start, storing max end).
// Supports insert, erase of a specific interval, and point queries:
// all intervals [lo,hi] with lo <= x <= hi.
struct IntervalTree {
    struct Node {
        int lo, hi, maxhi;
        Node *l, *r;
        Node(int a, int b) : lo(a), hi(b), maxhi(b), l(nullptr), r(nullptr) {}
    };
    Node *root = nullptr;

    ~IntervalTree() { destroy(root); }
    static void destroy(Node* t) { if (t) { destroy(t->l); destroy(t->r); delete t; } }

    static int maxOf(const Node* t) { return t ? t->maxhi : INT_MIN; }
    static bool lt(int l1, int h1, int l2, int h2) { return l1 != l2 ? l1 < l2 : h1 < h2; }

    void insert(int lo, int hi) { root = insertRec(root, lo, hi); }
    static Node* insertRec(Node* t, int lo, int hi) {
        if (!t) return new Node(lo, hi);
        if (lt(lo, hi, t->lo, t->hi)) t->l = insertRec(t->l, lo, hi);
        else t->r = insertRec(t->r, lo, hi); // duplicates go right
        t->maxhi = std::max({t->hi, maxOf(t->l), maxOf(t->r)});
        return t;
    }

    bool erase(int lo, int hi) { return eraseRec(root, lo, hi); }
    static bool eraseRec(Node*& t, int lo, int hi) {
        if (!t) return false;
        if (lt(lo, hi, t->lo, t->hi)) return eraseRec(t->l, lo, hi);
        if (lt(t->lo, t->hi, lo, hi)) return eraseRec(t->r, lo, hi);
        Node* dead = t;
        if (!t->l) { t = t->r; delete dead; }
        else if (!t->r) { t = t->l; delete dead; }
        else {
            Node* s = t->r; while (s->l) s = s->l; // in-order successor
            t->lo = s->lo; t->hi = s->hi;
            eraseMin(t->r);
        }
        t->maxhi = std::max({t->hi, maxOf(t->l), maxOf(t->r)});
        return true;
    }
    static void eraseMin(Node*& t) {
        if (!t) return;
        if (!t->l) { Node* d = t; t = t->r; delete d; }
        else eraseMin(t->l);
        if (t) t->maxhi = std::max({t->hi, maxOf(t->l), maxOf(t->r)});
    }

    std::vector<std::pair<int,int>> query(int x) const {
        std::vector<std::pair<int,int>> out;
        queryRec(root, x, out);
        return out;
    }
    static void queryRec(const Node* t, int x, std::vector<std::pair<int,int>>& out) {
        if (!t || t->maxhi < x) return;          // whole subtree ends before x
        queryRec(t->l, x, out);                  // left lo's may still be <= x
        if (t->lo <= x && x <= t->hi) out.push_back({t->lo, t->hi});
        if (t->lo <= x) queryRec(t->r, x, out);  // right lo's are >= t->lo
    }
};

int main() {
    using IV = std::pair<int,int>;
    auto has = [](const std::vector<IV>& v, IV e) {
        return std::find(v.begin(), v.end(), e) != v.end();
    };

    IntervalTree t;
    assert(t.query(0).empty());               // empty tree

    t.insert(1,5); t.insert(6,10); t.insert(3,3);
    t.insert(0,0); t.insert(10,20);

    auto q = t.query(3);
    assert(q.size() == 2 && has(q, IV{1,5}) && has(q, IV{3,3}));

    q = t.query(0);
    assert(q.size() == 1 && q[0] == IV{0,0});

    q = t.query(5);                           // touching an endpoint
    assert(q.size() == 1 && q[0] == IV{1,5});

    q = t.query(10);                          // touching endpoints of two intervals
    assert(q.size() == 2 && has(q, IV{6,10}) && has(q, IV{10,20}));

    assert(t.query(100).empty());             // point beyond everything

    t.erase(3,3);
    q = t.query(3);
    assert(q.size() == 1 && q[0] == IV{1,5});

    t.erase(6,10);
    q = t.query(10);
    assert(q.size() == 1 && q[0] == IV{10,20});

    t.erase(2,2);                             // nonexistent: no-op
    q = t.query(3);
    assert(q.size() == 1 && q[0] == IV{1,5});

    t.erase(1,5); t.erase(0,0); t.erase(10,20);
    assert(t.query(0).empty() && t.query(5).empty() &&
           t.query(10).empty() && t.query(1000).empty());

    IntervalTree u;                           // root erase + max-end fixup
    u.insert(1,100); u.insert(2,3); u.insert(50,60);
    assert(u.query(55).size() == 2);
    u.erase(1,100);
    q = u.query(55);
    assert(q.size() == 1 && q[0] == IV{50,60});
    assert(u.query(2).size() == 1);

    IntervalTree d;                           // duplicate intervals
    d.insert(5,5); d.insert(5,5);
    assert(d.query(5).size() == 2);
    d.erase(5,5);
    assert(d.query(5).size() == 1);
    d.erase(5,5);
    assert(d.query(5).empty());

    return 0; // any failed assert aborts with nonzero status
}
