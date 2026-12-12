// Interval tree: insert, erase, and query for every interval overlapping a point.
// A treap keyed by (lo, hi), augmented with per-subtree min-lo / max-hi so that a
// query skips whole subtrees that cannot reach the point.  Intervals are closed
// [lo, hi]: point p overlaps [lo, hi] iff lo <= p <= hi, so touching an endpoint
// counts as an overlap.  Duplicates are allowed; erase() removes one copy.
#include <algorithm>
#include <cassert>
#include <random>
#include <vector>

struct Interval {
    int lo, hi;
};
inline bool operator<(const Interval& a, const Interval& b) {
    return a.lo < b.lo || (a.lo == b.lo && a.hi < b.hi);
}
inline bool operator==(const Interval& a, const Interval& b) {
    return a.lo == b.lo && a.hi == b.hi;
}

class IntervalTree {
public:
    IntervalTree() = default;
    ~IntervalTree() { destroy(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(const Interval& iv) { root_ = insertRec(root_, iv, rng_()); ++size_; }

    bool erase(const Interval& iv) {  // removes one copy; false if not stored
        Node *a = nullptr, *bc = nullptr, *eq = nullptr, *gt = nullptr;
        split(root_, [&](const Node* n) { return n->iv < iv; }, a, bc);
        split(bc, [&](const Node* n) { return !(iv < n->iv); }, eq, gt);
        if (!eq) { root_ = merge(a, gt); return false; }
        eq = popLast(eq);
        --size_;
        root_ = merge(merge(a, eq), gt);
        return true;
    }

    std::vector<Interval> query(int p) const {  // every [lo, hi] with lo <= p <= hi
        std::vector<Interval> out;
        collect(root_, p, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    bool empty() const { return size_ == 0; }
    int size() const { return size_; }

private:
    struct Node {
        Interval iv;
        unsigned pri;
        Node *l, *r;
        int minLo, maxHi;  // extremes over the whole subtree
        Node(const Interval& v, unsigned p)
            : iv(v), pri(p), l(nullptr), r(nullptr), minLo(v.lo), maxHi(v.hi) {}
    };
    Node* root_ = nullptr;
    int size_ = 0;
    std::mt19937 rng_{0x9e3779b9u};

    static void pull(Node* n) {
        n->minLo = n->iv.lo;
        n->maxHi = n->iv.hi;
        if (n->l) { n->minLo = std::min(n->minLo, n->l->minLo); n->maxHi = std::max(n->maxHi, n->l->maxHi); }
        if (n->r) { n->minLo = std::min(n->minLo, n->r->minLo); n->maxHi = std::max(n->maxHi, n->r->maxHi); }
    }
    static Node* rotR(Node* y) {
        Node* x = y->l; y->l = x->r; x->r = y; pull(y); pull(x); return x;
    }
    static Node* rotL(Node* x) {
        Node* y = x->r; x->r = y->l; y->l = x; pull(x); pull(y); return y;
    }
    static Node* merge(Node* a, Node* b) {  // every key of a is <= every key of b
        if (!a) return b;
        if (!b) return a;
        if (a->pri > b->pri) { a->r = merge(a->r, b); pull(a); return a; }
        b->l = merge(a, b->l); pull(b); return b;
    }
    template <class Less>  // splits t into (left, right); left gets keys with less(key)
    static void split(Node* t, const Less& less, Node*& left, Node*& right) {
        if (!t) { left = right = nullptr; return; }
        if (less(t)) { split(t->r, less, t->r, right); left = t; pull(left); }
        else { split(t->l, less, left, t->l); right = t; pull(right); }
    }
    static Node* popLast(Node* t) {  // detaches the subtree's in-order maximum
        if (!t->r) { Node* n = t->l; delete t; return n; }
        t->r = popLast(t->r); pull(t); return t;
    }
    Node* insertRec(Node* t, const Interval& iv, unsigned pri) {
        if (!t) return new Node(iv, pri);
        if (iv < t->iv) {
            t->l = insertRec(t->l, iv, pri);
            if (t->l->pri > t->pri) t = rotR(t);
        } else {
            t->r = insertRec(t->r, iv, pri);
            if (t->r->pri > t->pri) t = rotL(t);
        }
        pull(t);
        return t;
    }
    void collect(Node* t, int p, std::vector<Interval>& out) const {
        if (!t || p < t->minLo || t->maxHi < p) return;  // subtree cannot hit p
        collect(t->l, p, out);
        if (t->iv.lo <= p && p <= t->iv.hi) out.push_back(t->iv);
        collect(t->r, p, out);
    }
    static void destroy(Node* t) {
        if (t) { destroy(t->l); destroy(t->r); delete t; }
    }
};

int main() {
    auto expect = [](const IntervalTree& tr, int p, const std::vector<Interval>& want) {
        assert(tr.query(p) == want);
    };

    IntervalTree t;  // empty tree
    assert(t.empty() && t.size() == 0);
    expect(t, 0, {});
    assert(!t.erase({1, 2}));  // erasing from an empty tree is a no-op
    t.insert({0, 0});
    expect(t, 0, {{0, 0}});
    assert(t.erase({0, 0}) && t.empty());
    expect(t, 0, {});

    t.insert({1, 5});
    t.insert({6, 9});
    t.insert({-3, 0});
    t.insert({4, 4});
    t.insert({2, 8});
    assert(t.size() == 5 && !t.empty());
    // Overlap: the point lies strictly inside several intervals.
    expect(t, 3, {{1, 5}, {2, 8}, {4, 4}});
    // Touching an endpoint still counts as an overlap (closed intervals).
    expect(t, 1, {{1, 5}});          // lo of [1, 5]
    expect(t, 0, {{-3, 0}});         // hi of [-3, 0]
    expect(t, 5, {{1, 5}, {2, 8}});  // hi of [1, 5]
    expect(t, 4, {{1, 5}, {2, 8}, {4, 4}});
    // Outside every interval.
    expect(t, -4, {});
    expect(t, 10, {});
    // Erase one interval; erasing it again fails.
    assert(t.erase({2, 8}));
    assert(!t.erase({2, 8}));
    assert(t.size() == 4);
    expect(t, 3, {{1, 5}, {4, 4}});
    expect(t, 6, {{6, 9}});
    // Duplicates: a single erase removes exactly one copy.
    t.insert({7, 7});
    t.insert({7, 7});
    assert(t.query(7).size() == 3);
    assert(t.erase({7, 7}));
    assert(t.query(7).size() == 2);
    // Erase everything; the tree is empty again.
    for (Interval iv : {Interval{1, 5}, Interval{6, 9}, Interval{-3, 0},
                        Interval{4, 4}, Interval{7, 7}})
        assert(t.erase(iv));
    assert(t.empty());
    expect(t, 3, {});

    // Randomized stress test against a brute-force reference.
    std::mt19937 rng(1234567u);
    IntervalTree rt;
    std::vector<Interval> ref;
    for (int step = 0; step < 2000; ++step) {
        if (!ref.empty() && rng() % 2 == 0) {
            auto it = ref.begin() + static_cast<long>(rng() % ref.size());
            assert(rt.erase(*it));
            ref.erase(it);
        } else {
            Interval iv{static_cast<int>(rng() % 41) - 20, 0};
            iv.hi = iv.lo + static_cast<int>(rng() % 9);
            rt.insert(iv);
            ref.push_back(iv);
        }
        int p = static_cast<int>(rng() % 45) - 22;
        std::vector<Interval> want;
        for (const Interval& e : ref)
            if (e.lo <= p && p <= e.hi) want.push_back(e);
        std::sort(want.begin(), want.end());
        assert(rt.query(p) == want);
        assert(rt.size() == static_cast<int>(ref.size()));
    }
    for (const Interval& e : ref) assert(rt.erase(e));
    assert(rt.empty());
    expect(rt, 0, {});
    return 0;
}
