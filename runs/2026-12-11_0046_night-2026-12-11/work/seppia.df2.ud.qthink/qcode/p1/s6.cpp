#include <cassert>
#include <vector>
#include <set>
#include <utility>
#include <algorithm>
#include <climits>
#include <cstddef>
#include <random>
using namespace std;

// Augmented balanced BST (treap) interval tree keyed by (lo, hi).
// Each node stores maxHi of its subtree; query(p) returns every stored
// interval [lo,hi] with lo <= p <= hi. Duplicate intervals are ignored
// (set semantics); the in-order traversal yields results already sorted.
class IntervalTree {
    struct Node {
        int lo, hi, maxHi;
        unsigned pr;
        Node *l, *r;
        Node(int a, int b) : lo(a), hi(b), maxHi(b), pr(rng()), l(nullptr), r(nullptr) {}
    };
    static unsigned rng() { static mt19937 g(0x9E3779B9u); return g(); }

    Node* root = nullptr;

    static void pull(Node* n) {
        int m = n->hi;
        if (n->l) m = max(m, n->l->maxHi);
        if (n->r) m = max(m, n->r->maxHi);
        n->maxHi = m;
    }
    static Node* rotL(Node* y) { Node* x = y->r; y->r = x->l; x->l = y; pull(y); pull(x); return x; }
    static Node* rotR(Node* x) { Node* y = x->l; x->l = y->r; y->r = x; pull(x); pull(y); return y; }
    static Node* mergeT(Node* a, Node* b) {
        if (!a) return b;
        if (!b) return a;
        if (a->pr > b->pr) { a->r = mergeT(a->r, b); pull(a); return a; }
        b->l = mergeT(a, b->l); pull(b); return b;
    }
    static Node* ins(Node* t, Node* n) {
        if (!t) return n;
        if (make_pair(n->lo, n->hi) < make_pair(t->lo, t->hi)) {
            t->l = ins(t->l, n);
            if (t->l->pr > t->pr) t = rotR(t);
        } else if (make_pair(n->lo, n->hi) > make_pair(t->lo, t->hi)) {
            t->r = ins(t->r, n);
            if (t->r->pr > t->pr) t = rotL(t);
        } else {
            delete n; // duplicate interval ignored (set semantics)
        }
        pull(t);
        return t;
    }
    static Node* era(Node* t, int lo, int hi) {
        if (!t) return nullptr;
        auto k = make_pair(lo, hi);
        if (k < make_pair(t->lo, t->hi)) t->l = era(t->l, lo, hi);
        else if (k > make_pair(t->lo, t->hi)) t->r = era(t->r, lo, hi);
        else { Node* m = mergeT(t->l, t->r); delete t; t = m; }
        if (t) pull(t);
        return t;
    }
    void collect(Node* n, int p, vector<pair<int,int>>& out) const {
        if (!n || n->maxHi < p) return;            // subtree max high < p -> none can contain p
        collect(n->l, p, out);
        if (n->lo <= p && p <= n->hi) out.push_back({n->lo, n->hi});
        collect(n->r, p, out);
    }
    static void freeTree(Node* n) { if (!n) return; freeTree(n->l); freeTree(n->r); delete n; }
    static void countTree(Node* n, size_t& c) { if (!n) return; ++c; countTree(n->l, c); countTree(n->r, c); }

public:
    IntervalTree() = default;
    ~IntervalTree() { freeTree(root); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(int lo, int hi) { assert(lo <= hi); root = ins(root, new Node(lo, hi)); }

    bool erase(int lo, int hi) {
        Node* t = root;
        while (t) {
            auto k = make_pair(t->lo, t->hi);
            if (make_pair(lo, hi) == k) break;
            t = (make_pair(lo, hi) < k) ? t->l : t->r;
        }
        if (!t) return false;
        root = era(root, lo, hi);
        return true;
    }

    vector<pair<int,int>> query(int p) const {
        vector<pair<int,int>> out;
        collect(root, p, out);
        sort(out.begin(), out.end()); // in-order is already sorted; sort for explicitness
        return out;
    }

    size_t size() const { size_t c = 0; countTree(root, c); return c; }
};

int main() {
    // Empty tree.
    IntervalTree empty;
    assert(empty.query(0).empty());
    assert(empty.query(-100).empty());
    assert(!empty.erase(1, 5));
    assert(empty.size() == 0);

    IntervalTree t;
    t.insert(1, 5);
    t.insert(6, 10);
    t.insert(3, 7);

    // Overlaps and touching endpoints.
    { auto r = t.query(4); assert(r.size() == 2); assert(r[0] == make_pair(1,5) && r[1] == make_pair(3,7)); }
    { auto r = t.query(5); assert(r.size() == 2); assert(r[0] == make_pair(1,5) && r[1] == make_pair(3,7)); } // 5 = high endpoint of [1,5]
    { auto r = t.query(6); assert(r.size() == 2); assert(r[0] == make_pair(3,7) && r[1] == make_pair(6,10)); } // 6 = low endpoint of [6,10]
    { auto r = t.query(7); assert(r.size() == 2); assert(r[0] == make_pair(3,7) && r[1] == make_pair(6,10)); } // 7 = high endpoint of [3,7]
    { auto r = t.query(10); assert(r.size() == 1 && r[0] == make_pair(6,10)); }
    { auto r = t.query(0); assert(r.empty()); }
    { auto r = t.query(11); assert(r.empty()); }

    // Erase (existing and non-existing), then re-query.
    assert(t.erase(3, 7));
    assert(!t.erase(3, 7));   // already gone
    assert(!t.erase(99, 99)); // never existed
    { auto r = t.query(4); assert(r.size() == 1 && r[0] == make_pair(1,5)); }
    { auto r = t.query(6); assert(r.size() == 1 && r[0] == make_pair(6,10)); }
    { auto r = t.query(5); assert(r.size() == 1 && r[0] == make_pair(1,5)); }

    // Erase a node that may be the root (merge of both subtrees).
    assert(t.erase(1, 5));
    assert(t.query(5).empty());
    { auto r = t.query(6); assert(r.size() == 1 && r[0] == make_pair(6,10)); }

    // Duplicate insert is ignored (set semantics); distinct intervals sharing lo are kept.
    size_t before = t.size();
    t.insert(6, 10);
    assert(t.size() == before);
    { IntervalTree s; s.insert(5,5); s.insert(5,9);
      auto r = s.query(5); assert(r.size() == 2);
      assert(r[0] == make_pair(5,5) && r[1] == make_pair(5,9));
      assert(s.query(4).empty() && s.query(10).empty()); }

    // Randomized cross-check against a brute-force set.
    {
        IntervalTree rt; set<pair<int,int>> ref;
        mt19937 g(7);
        for (int i = 0; i < 3000; ++i) {
            int a = (int)(g() % 20), b = a + (int)(g() % 20);
            if (g() % 2) {
                if (ref.insert({a, b}).second) rt.insert(a, b);
            } else if (!ref.empty()) {
                auto it = next(ref.begin(), g() % ref.size());
                assert(rt.erase(it->first, it->second));
                ref.erase(it);
            }
            int p = (int)(g() % 25);
            vector<pair<int,int>> exp;
            for (auto& iv : ref) if (iv.first <= p && p <= iv.second) exp.push_back(iv);
            sort(exp.begin(), exp.end());
            assert(rt.query(p) == exp);
            assert(rt.size() == ref.size());
        }
    }

    return 0;
}
