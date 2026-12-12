// Interval tree: insert, erase and point queries (all intervals covering a
// given point).  Structure: a randomized balanced BST (treap) keyed by (lo,hi)
// in lexicographic order, augmented with maxHi = the largest hi in a subtree.
// A query drops every subtree whose intervals all end before the point and
// reports the hits in increasing (lo, hi) order.
#include <algorithm>
#include <cassert>
#include <initializer_list>
#include <iostream>
#include <random>
#include <vector>

class IntervalTree {
public:
    struct Interval {
        int lo = 0, hi = 0;
        bool valid() const { return lo <= hi; }
        bool overlaps(int p) const { return lo <= p && p <= hi; }
        bool operator<(const Interval& o) const { return lo < o.lo || (lo == o.lo && hi < o.hi); }
        bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
    };
    using Vec = std::vector<Interval>;

    IntervalTree() = default;
    ~IntervalTree() { clear(); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    bool insert(Interval iv) {                   // false when lo > hi
        if (!iv.valid()) return false;
        Node *a = nullptr, *b = nullptr;         // a: keys <= iv, b: keys > iv
        split(root_, iv, a, b);
        root_ = merge(merge(a, new Node(iv, rnd())), b);
        ++size_;
        return true;
    }
    bool erase(const Interval& iv) {             // removes one matching copy
        if (!eraseAt(root_, iv)) return false;
        --size_;
        return true;
    }
    Vec query(int p) const { Vec out; collect(root_, p, out); return out; }

    int  size()  const { return size_; }
    bool empty() const { return size_ == 0; }
    int  depth() const { return depthOf(root_); }
    void clear()     { destroy(root_); root_ = nullptr; size_ = 0; }

private:
    struct Node {
        Interval iv;
        int      maxHi;         // largest hi in this subtree
        unsigned pri;
        Node*    l = nullptr;
        Node*    r = nullptr;
        Node(const Interval& x, unsigned p) : iv(x), maxHi(x.hi), pri(p) {}
    };
    Node*        root_ = nullptr;
    int          size_ = 0;
    std::mt19937 rnd_{0x5DEECE66Du};

    static void pull(Node* t) {
        int m = t->iv.hi;
        if (t->l && t->l->maxHi > m) m = t->l->maxHi;
        if (t->r && t->r->maxHi > m) m = t->r->maxHi;
        t->maxHi = m;
    }
    static void split(Node* t, const Interval& k, Node*& a, Node*& b) {
        if (!t) { a = b = nullptr; return; }
        if (k < t->iv) { split(t->l, k, a, t->l); b = t; }
        else           { split(t->r, k, t->r, b); a = t; }
        pull(t);
    }
    static Node* merge(Node* a, Node* b) {
        if (!a) return b;
        if (!b) return a;
        if (a->pri > b->pri) { a->r = merge(a->r, b); pull(a); return a; }
        b->l = merge(a, b->l); pull(b); return b;
    }
    static bool eraseAt(Node*& t, const Interval& k) {
        if (!t) return false;
        if (k < t->iv) { bool f = eraseAt(t->l, k); pull(t); return f; }
        if (t->iv < k) { bool f = eraseAt(t->r, k); pull(t); return f; }
        Node* gone = t;
        t = merge(gone->l, gone->r);      // merge() refreshes maxHi
        delete gone;
        return true;
    }
    static void collect(const Node* t, int p, Vec& out) {
        if (!t || t->maxHi < p) return;                     // none reaches p
        if (t->iv.lo > p) { collect(t->l, p, out); return; }  // right too far
        collect(t->l, p, out);
        if (t->iv.hi >= p) out.push_back(t->iv);            // lo <= p <= hi
        collect(t->r, p, out);
    }
    static void destroy(Node* t) {
        if (!t) return;
        destroy(t->l); destroy(t->r); delete t;
    }
    static int depthOf(const Node* t) { return t ? 1 + std::max(depthOf(t->l), depthOf(t->r)) : 0; }
};

using IV  = IntervalTree::Interval;
using IVV = std::vector<IV>;

static IVV ivs(std::initializer_list<IV> xs) { return IVV(xs); }   // macro-safe

static void testEmptyTree() {
    IntervalTree t;
    assert(t.empty() && t.size() == 0 && t.depth() == 0);
    assert(t.query(-7).empty() && t.query(0).empty() && t.query(42).empty());
    assert(!t.erase({4, 8}));                       // erase from an empty tree
    assert(!t.insert({9, 4}));                      // lo > hi is rejected
    assert(t.insert({4, 8}));
    assert(t.size() == 1 && t.query(3).empty());
    assert(t.query(4) == ivs(IV{4, 8}));            // both endpoints inclusive
    assert(t.query(8) == ivs(IV{4, 8}));
    assert(t.query(9).empty());
    assert(t.erase({4, 8}));
    assert(!t.erase({4, 8}) && t.empty() && t.query(6).empty());
}

static void testTouchingEndpoints() {
    IntervalTree t;
    assert(t.insert({1, 5}) && t.insert({5, 9}) && t.insert({7, 10}));
    assert(t.insert({3, 3}));                       // degenerate interval
    assert(t.size() == 4);
    assert(t.query(0).empty() && t.query(11).empty());   // strictly outside
    assert(t.query(1)  == ivs(IV{1, 5}));
    assert(t.query(3)  == ivs(IV{1, 5}, IV{3, 3}));
    assert(t.query(5)  == ivs(IV{1, 5}, IV{5, 9}));      // shared endpoint 5
    assert(t.query(6)  == ivs(IV{5, 9}));
    assert(t.query(7)  == ivs(IV{5, 9}, IV{7, 10}));     // shared endpoint 7
    assert(t.query(10) == ivs(IV{7, 10}));
}

static void testErase() {
    IntervalTree t;
    assert(t.insert({1, 5}) && t.insert({5, 9}) && t.insert({5, 9}));
    assert(t.insert({20, 30}));
    assert(t.size() == 4);
    assert(t.erase({20, 30}));                      // rightmost / deepest node
    assert(!t.erase({500, 600}));                   // not present
    assert(t.query(25).empty() && t.size() == 3);
    assert(t.erase({5, 9}));                        // one of two copies only
    assert(t.size() == 2);
    assert(t.query(5) == ivs(IV{1, 5}, IV{5, 9}));
    assert(t.query(6) == ivs(IV{5, 9}));
    assert(t.erase({1, 5}) && t.erase({5, 9}));
    assert(t.empty() && t.query(2).empty());
    t.clear();
    assert(t.empty() && t.depth() == 0);
}

static void checkAll(const IntervalTree& t, const std::vector<IV>& src) {
    for (int p = -15; p <= 70; ++p) {
        IVV want;
        for (const IV& iv : src) if (iv.overlaps(p)) want.push_back(iv);
        std::sort(want.begin(), want.end());
        assert(t.query(p) == want);
    }
}

static void testRandomized() {
    std::mt19937 g(20240517u);
    IntervalTree t;
    std::vector<IV> all;
    for (int i = 0; i < 3000; ++i) {
        int lo = static_cast<int>(g() % 61) - 10;
        all.push_back({lo, lo + static_cast<int>(g() % 15)});
        assert(t.insert(all.back()));
    }
    assert(t.size() == 3000 && t.depth() <= 100);       // still shallow
    checkAll(t, all);
    std::vector<IV> keep;
    for (size_t i = 0; i < all.size(); ++i) {
        if (i % 2 == 0) assert(t.erase(all[i]));
        else keep.push_back(all[i]);
    }
    assert(t.size() == static_cast<int>(keep.size()));
    checkAll(t, keep);
    t.clear();
    assert(t.empty() && t.depth() == 0 && t.query(0).empty());
}

int main() {
    testEmptyTree();
    testTouchingEndpoints();
    testErase();
    testRandomized();
    std::cout << "all interval tree tests passed\n";
}
