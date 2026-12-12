#include <cassert>
#include <algorithm>
#include <climits>
#include <vector>
using namespace std;

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const { return lo != o.lo ? lo < o.lo : hi < o.hi; }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

struct Node {
    Interval iv; int seq; Node *l = nullptr, *r = nullptr; int h = 1, mx;
    Node(Interval i, int s) : iv(i), seq(s), mx(i.hi) {}
};

static int H(Node* n)  { return n ? n->h  : 0; }
static int MX(Node* n) { return n ? n->mx : INT_MIN; }
static void pull(Node* n) {
    n->h  = 1 + max(H(n->l), H(n->r));
    n->mx = max({n->iv.hi, MX(n->l), MX(n->r)});
}
static int cmpKey(const Interval& a, const Interval& b) {
    if (a.lo != b.lo) return a.lo < b.lo ? -1 : 1;
    if (a.hi != b.hi) return a.hi < b.hi ? -1 : 1;
    return 0;
}
static int bf(Node* n) { return H(n->l) - H(n->r); }
static Node* rotR(Node* y){ Node* x=y->l; y->l=x->r; x->r=y; pull(y); pull(x); return x; }
static Node* rotL(Node* x){ Node* y=x->r; x->r=y->l; y->l=x; pull(x); pull(y); return y; }
static Node* bal(Node* n) {
    pull(n); int b = bf(n);
    if (b >  1) { if (bf(n->l) < 0) n->l = rotL(n->l); return rotR(n); }
    if (b < -1) { if (bf(n->r) > 0) n->r = rotR(n->r); return rotL(n); }
    return n;
}
static void freeTree(Node* n){ if(!n) return; freeTree(n->l); freeTree(n->r); delete n; }

class IntervalTree {
    Node* root = nullptr;
    int nextSeq = 0;
    Node* ins(Node* n, Interval iv) {
        if (!n) return new Node(iv, nextSeq++);
        if (cmpKey(iv, n->iv) < 0) n->l = ins(n->l, iv);
        else                       n->r = ins(n->r, iv); // c >= 0 (duplicates go right)
        return bal(n);
    }
    Node* eraseMin(Node* n) {
        if (!n->l) { Node* r = n->r; delete n; return r; }
        n->l = eraseMin(n->l); return bal(n);
    }
    Node* er(Node* n, Interval t) {
        if (!n) return nullptr;
        int c = cmpKey(t, n->iv);
        if (c < 0)       n->l = er(n->l, t);
        else if (c > 0)  n->r = er(n->r, t);
        else {
            if (!n->l) { Node* r = n->r; delete n; return r; }
            if (!n->r) { Node* l = n->l; delete n; return l; }
            Node* s = n->r; while (s->l) s = s->l;
            n->iv = s->iv; n->seq = s->seq;   // move successor up ...
            n->r = eraseMin(n->r);            // ... and delete it below
        }
        return bal(n);
    }
    void q(Node* n, int p, vector<Interval>& out) const {
        if (!n || n->mx < p) return;          // subtree's max right endpoint < p
        q(n->l, p, out);
        if (n->iv.lo <= p && p <= n->iv.hi) out.push_back(n->iv);
        if (n->iv.lo <= p) q(n->r, p, out);   // right subtree lows >= n.lo
    }
    int count(Node* n) const { return n ? 1 + count(n->l) + count(n->r) : 0; }
public:
    ~IntervalTree() { freeTree(root); }
    void insert(Interval iv) { root = ins(root, iv); }
    void erase(Interval t)   { root = er(root, t); }
    vector<Interval> query(int p) const {
        vector<Interval> out; q(root, p, out); sort(out.begin(), out.end()); return out;
    }
    bool empty() const { return !root; }
    int  size()  const { return count(root); }
};

int main() {
    // empty tree
    IntervalTree t;
    assert(t.empty());
    assert(t.query(0).empty());
    t.erase(Interval{1, 2});                  // erase on empty tree must not crash
    assert(t.query(0).empty());

    // overlaps and touching endpoints
    t.insert({1,5}); t.insert({2,3}); t.insert({6,8}); t.insert({4,9}); t.insert({10,12});
    assert(t.size() == 5);
    assert((t.query(3)  == vector<Interval>{{1,5},{2,3}}));
    assert((t.query(6)  == vector<Interval>{{4,9},{6,8}}));
    assert((t.query(5)  == vector<Interval>{{1,5},{4,9}}));   // touches hi of [1,5]
    assert((t.query(10) == vector<Interval>{{10,12}}));        // touches lo of [10,12]
    assert(t.query(0).empty());

    // gap between two disjoint intervals
    IntervalTree g; g.insert({1,3}); g.insert({5,7});
    assert(g.query(4).empty());
    assert((g.query(3) == vector<Interval>{{1,3}}));           // touching hi
    assert((g.query(5) == vector<Interval>{{5,7}}));           // touching lo

    // erase
    t.erase({6,8});
    assert(t.size() == 4);
    assert((t.query(6) == vector<Interval>{{4,9}}));
    t.erase({10,12});
    assert(t.query(12).empty());
    t.erase({4,9}); t.erase({2,3}); t.erase({1,5});
    assert(t.empty());
    t.erase({99,99});                                          // erase missing -> no-op
    assert(t.empty());

    // duplicates are allowed
    IntervalTree d; d.insert({2,4}); d.insert({2,4});
    assert((d.query(3) == vector<Interval>{{2,4},{2,4}}));
    d.erase({2,4});
    assert((d.query(3) == vector<Interval>{{2,4}}));

    return 0;
}
