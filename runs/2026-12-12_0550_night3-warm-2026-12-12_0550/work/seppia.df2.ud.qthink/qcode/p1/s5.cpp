#include <cassert>
#include <algorithm>
#include <vector>
#include <utility>
#include <climits>
using namespace std;

using Ivl = pair<int,int>; // closed interval [lo, hi]

class IntervalTree {
    struct Node {
        int lo, hi, height = 1;
        Node *l = nullptr, *r = nullptr;
        int maxHi;
        Node(int a, int b) : lo(a), hi(b), maxHi(b) {}
    };
    Node* root = nullptr;

    static int H(Node* n) { return n ? n->height : 0; }
    static int M(Node* n) { return n ? n->maxHi : INT_MIN; }
    static void upd(Node* n) {
        n->height = 1 + max(H(n->l), H(n->r));
        n->maxHi  = max(n->hi, max(M(n->l), M(n->r)));
    }
    static Node* rotR(Node* y) {
        Node* x = y->l; y->l = x->r; x->r = y; upd(y); upd(x); return x;
    }
    static Node* rotL(Node* x) {
        Node* y = x->r; x->r = y->l; y->l = x; upd(x); upd(y); return y;
    }
    static int bf(Node* n) { return H(n->l) - H(n->r); }
    static Node* balance(Node* n) {
        upd(n);
        int b = bf(n);
        if (b > 1)  { if (bf(n->l) < 0) n->l = rotL(n->l); return rotR(n); }
        if (b < -1) { if (bf(n->r) > 0) n->r = rotR(n->r); return rotL(n); }
        return n;
    }
    Node* ins(Node* n, int lo, int hi) {
        if (!n) return new Node(lo, hi);
        if (Ivl(lo,hi) < Ivl(n->lo,n->hi)) n->l = ins(n->l, lo, hi);
        else                               n->r = ins(n->r, lo, hi);
        return balance(n);
    }
    Node* erm(Node* n, int lo, int hi) {
        if (!n) return nullptr;
        Ivl k(lo, hi), v(n->lo, n->hi);
        if (k < v)      n->l = erm(n->l, lo, hi);
        else if (v < k) n->r = erm(n->r, lo, hi);
        else {
            if (!n->l)          { Node* r = n->r; delete n; return r; }
            if (!n->r)          { Node* l = n->l; delete n; return l; }
            Node* s = n->r; while (s->l) s = s->l;
            n->lo = s->lo; n->hi = s->hi;
            n->r = erm(n->r, s->lo, s->hi);
        }
        return balance(n);
    }
    static void q(const Node* n, int p, vector<Ivl>& out) {
        if (!n || n->maxHi < p) return;          // subtree cannot reach p
        if (n->lo <= p) {
            q(n->l, p, out);
            if (p <= n->hi) out.push_back({n->lo, n->hi});
            if (M(n->r) >= p) q(n->r, p, out);
        } else {
            q(n->l, p, out);                     // all right-side lo's exceed p
        }
    }
public:
    ~IntervalTree() { clear(); }
    bool insert(int lo, int hi) {                 // false if duplicate
        assert(lo <= hi);
        if (contains(lo, hi)) return false;
        root = ins(root, lo, hi);
        return true;
    }
    bool erase(int lo, int hi) {
        if (!contains(lo, hi)) return false;
        root = erm(root, lo, hi);
        return true;
    }
    bool contains(int lo, int hi) const {
        Node* n = root;
        while (n) {
            Ivl v(n->lo, n->hi), k(lo, hi);
            if (k == v) return true;
            n = (k < v) ? n->l : n->r;
        }
        return false;
    }
    // all intervals [lo,hi] with lo <= p <= hi (touching endpoints count)
    void query(int p, vector<Ivl>& out) const {
        out.clear();
        q(root, p, out);
        sort(out.begin(), out.end());
    }
    void clear() {
        (function<void(Node*)>([&](auto&& self, Node* n) {
            if (!n) return;
            self(self, n->l); self(self, n->r); delete n;
        }))(root);
        root = nullptr;
    }
};

int main() {
    IntervalTree t;
    vector<Ivl> res;

    // empty tree
    t.query(0, res);           assert(res.empty());
    assert(!t.contains(1, 2));
    assert(!t.erase(1, 2));

    t.insert(1, 3); t.insert(5, 7); t.insert(2, 2);
    t.insert(0, 10); t.insert(10, 12);
    assert(!t.insert(1, 3));               // duplicate rejected
    assert(t.contains(2, 2));

    t.query(2, res);                        // inside several intervals
    assert((res == vector<Ivl>{{0,10},{1,3},{2,2}}));

    t.query(3, res);                        // touching endpoint of [1,3]
    assert((res == vector<Ivl>{{0,10},{1,3}}));

    t.query(4, res);                        // between intervals: no overlap
    assert(res.empty());

    t.query(5, res);                        // touching endpoint of [5,7]
    assert((res == vector<Ivl>{{0,10},{5,7}}));

    t.query(10, res);                       // touching endpoints on both sides
    assert((res == vector<Ivl>{{0,10},{10,12}}));

    t.query(20, res);                       // past the right end
    assert(res.empty());

    assert(t.erase(2, 2));
    assert(!t.erase(2, 2));                 // already gone
    t.query(2, res);
    assert((res == vector<Ivl>{{0,10},{1,3}}));

    assert(t.erase(0, 10));                 // erase (former) root
    t.query(2, res);
    assert((res == vector<Ivl>{{1,3}}));
    t.query(11, res);
    assert((res == vector<Ivl>{{10,12}}));

    t.clear();
    t.query(1, res);
    assert(res.empty());
    assert(!t.contains(1, 3));
    assert(t.insert(1, 3));                 // usable after clear

    return 0;
}
