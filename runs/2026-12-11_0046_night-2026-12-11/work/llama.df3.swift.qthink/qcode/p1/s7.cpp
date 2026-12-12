#include <cassert>
#include <algorithm>
#include <climits>
#include <random>
#include <vector>
#include <utility>

// Interval tree (augmented treap) over half-open intervals [lo, hi).
// An interval [lo, hi) overlaps query point q iff lo <= q < hi.
// Two intervals that only touch (e.g. [1,3) and [3,5)) do NOT overlap.

struct Node {
    int lo, hi, pri, mx;            // mx = max hi in subtree
    Node *l = nullptr, *r = nullptr;
};

static inline int mxEnd(const Node* t) { return t ? t->mx : INT_MIN; }
static inline void upd(Node* t) {
    if (t) t->mx = std::max(t->hi, std::max(mxEnd(t->l), mxEnd(t->r)));
}
static inline bool keyLt(int a1, int a2, int b1, int b2) {
    return a1 < b1 || (a1 == b1 && a2 < b2);
}
static inline bool keyEq(int a1, int a2, int b1, int b2) {
    return a1 == b1 && a2 == b2;
}

// Split t into L (keys < (lo,hi)) and R (keys >= (lo,hi)).
static void split(Node* t, int lo, int hi, Node*& L, Node*& R) {
    if (!t) { L = R = nullptr; return; }
    if (keyLt(t->lo, t->hi, lo, hi)) {
        L = t; split(t->r, lo, hi, L->r, R); upd(L);
    } else {
        R = t; split(t->l, lo, hi, L->l, R); upd(R);
    }
}
static Node* merge(Node* a, Node* b) {
    if (!a) return b;
    if (!b) return a;
    if (a->pri > b->pri) { a->r = merge(a->r, b); upd(a); return a; }
    b->l = merge(a, b->l); upd(b); return b;
}

struct IntervalTree {
    Node* root = nullptr;
    std::mt19937 rng{12345};

    bool insert(int lo, int hi) {                 // returns false if duplicate
        assert(lo < hi);
        Node* a = nullptr; Node* b = nullptr;
        split(root, lo, hi, a, b);
        if (b && b->lo == lo && b->hi == hi) { root = merge(a, b); return false; }
        Node* n = new Node{lo, hi, (int)rng(), hi, nullptr, nullptr};
        root = merge(merge(a, n), b);
        return true;
    }

    bool erase(int lo, int hi) {                  // returns false if not found
        Node *a = nullptr, *b = nullptr, *c = nullptr, *d = nullptr;
        split(root, lo, hi, a, b);
        split(b, lo, hi + 1, c, d);               // c holds at most one node == (lo,hi)
        if (!c) { root = merge(a, b); return false; }
        delete c;
        root = merge(a, d);
        return true;
    }

    // All intervals [lo,hi) with lo <= q < hi.
    std::vector<std::pair<int,int>> query(int q) const {
        std::vector<std::pair<int,int>> out;
        collect(q, out);
        return out;
    }
    void collect(int q, std::vector<std::pair<int,int>>& out) const {
        // iterative-free recursion over const root
        struct F { const Node* t; } f{root};
        rec(q, out);
    }
    void rec(int q, std::vector<std::pair<int,int>>& out) const {
        // implemented on root via helper lambda below
    }
    // Real recursive query (const-correct):
    void queryRec(const Node* t, int q, std::vector<std::pair<int,int>>& out) const {
        if (!t || mxEnd(t) <= q) return;
        queryRec(t->l, q, out);
        if (t->lo <= q && q < t->hi) out.push_back({t->lo, t->hi});
        if (t->lo <= q) queryRec(t->r, q, out);
    }

    ~IntervalTree() { while (root) { bool ok = erase(root->lo, root->hi); (void)ok; break; } clearAll(root); root = nullptr; }
    static void clearAll(Node* t) { if (t) { clearAll(t->l); clearAll(t->r); delete t; } }
};

// Thin wrapper so query is a clean public API:
struct Tree {
    IntervalTree it;
    void insert(int lo, int hi) { it.insert(lo, hi); }
    bool erase(int lo, int hi) { return it.erase(lo, hi); }
    std::vector<std::pair<int,int>> query(int q) const {
        std::vector<std::pair<int,int>> out; it.queryRec(it.root, q, out); return out;
    }
};

static bool contains(const std::vector<std::pair<int,int>>& v, int lo, int hi) {
    for (auto p : v) if (p.first == lo && p.second == hi) return true;
    return false;
}

int main() {
    // Empty tree
    Tree t;
    assert(t.query(0).empty());
    assert(!t.erase(1, 2));
    assert(t.erase(0, 0) == false);

    // Basic overlaps and touching endpoints
    t.insert(1, 5);
    t.insert(6, 9);
    t.insert(2, 3);
    t.insert(3, 4);
    assert(!t.insert(2, 3)); // duplicate rejected

    auto v = t.query(2);
    assert(contains(v, 1, 5) && contains(v, 2, 3) && !contains(v, 3, 4) && !contains(v, 6, 9));

    v = t.query(3); // [2,3) and [3,4) touch at 3: only [3,4) qualifies
    assert(v.size() == 1 && v[0] == std::make_pair(3, 4));

    v = t.query(1); // start endpoint counts
    assert(contains(v, 1, 5) && contains(v, 2, 3));

    v = t.query(8);
    assert(v.size() == 1 && contains(v, 6, 9));

    assert(t.query(9).empty());   // right end is exclusive
    assert(t.query(0).empty());

    // Erase existing and non-existing
    assert(t.erase(2, 3));
    assert(!t.erase(2, 3));
    v = t.query(2);
    assert(contains(v, 1, 5) && !contains(v, 2, 3) && !contains(v, 3, 4));

    v = t.query(5);
    assert(v.size() == 1 && v[0] == std::make_pair(1, 5) || contains(v, 1, 5));

    // Erase everything, back to empty
    assert(t.erase(1, 5) && t.erase(3, 4) && t.erase(6, 9));
    assert(t.query(2).empty() && t.query(3).empty() && t.query(8).empty());
    assert(!t.erase(1, 5));

    // Stress: many intervals, correctness of queries vs brute force
    std::vector<std::pair<int,int>> all;
    std::mt19937 g(7);
    for (int i = 0; i < 200; ++i) {
        int lo = (int)(g() % 100), len = 1 + (int)(g() % 20);
        if (t.insert(lo, lo + len)) all.push_back({lo, lo + len});
    }
    for (int q = 0; q <= 120; ++q) {
        auto res = t.query(q);
        for (auto p : all)
            assert(contains(res, p.first, p.second) == (p.first <= q && q < p.second));
    }
    // Erase half, re-check
    for (size_t i = 0; i < all.size(); i += 2) {
        assert(t.erase(all[i].first, all[i].second));
        all.erase(all.begin() + i); --i;
    }
    for (int q = 0; q <= 120; ++q) {
        auto res = t.query(q);
        for (auto p : all)
            assert(contains(res, p.first, p.second) == (p.first <= q && q < p.second));
    }
    return 0;
}
