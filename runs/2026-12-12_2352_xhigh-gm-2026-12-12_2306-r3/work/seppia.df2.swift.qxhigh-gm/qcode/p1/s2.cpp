#include <algorithm>
#include <cassert>
#include <climits>
#include <cstddef>
#include <iostream>
#include <vector>

// Interval tree: a BST keyed by (lo, hi, id) where every subtree caches the
// maximum right endpoint (maxHi), so a point query prunes whole subtrees.
// Intervals are closed: p is covered by [lo, hi] iff lo <= p <= hi, hence an
// interval that merely touches p at an endpoint is reported.

class IntervalTree {
public:
    struct Interval { int lo, hi, id; };

    IntervalTree() = default;
    ~IntervalTree() { clear(); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    int insert(int lo, int hi) {                       // returns the fresh id
        assert(lo <= hi);
        Interval it{lo, hi, nextId_++};
        root_ = ins(root_, it);
        ++size_;
        return it.id;
    }

    void erase(const Interval& it) {                   // silent no-op if absent
        if (!find(root_, it)) return;
        root_ = del(root_, it);
        --size_;
    }

    std::vector<Interval> query(int p) const {         // every interval covering p
        std::vector<Interval> out;
        walk(root_, p, out);
        return out;
    }

    bool empty() const { return size_ == 0; }
    std::size_t size() const { return size_; }
    void clear() { destroy(root_); root_ = nullptr; size_ = 0; nextId_ = 0; }

private:
    struct Node {
        Interval it; int maxHi; Node *l = nullptr, *r = nullptr;
        explicit Node(Interval i) : it(i), maxHi(i.hi) {}
    };
    Node *root_ = nullptr;
    std::size_t size_ = 0;
    int nextId_ = 0;

    static bool less(const Interval& a, const Interval& b) {
        return a.lo != b.lo ? a.lo < b.lo
                            : (a.hi != b.hi ? a.hi < b.hi : a.id < b.id);
    }
    static bool same(const Interval& a, const Interval& b) {
        return a.lo == b.lo && a.hi == b.hi && a.id == b.id;
    }
    static int mx(Node* n) { return n ? n->maxHi : INT_MIN; }

    Node* ins(Node* n, Interval it) {
        if (!n) return new Node(it);
        if (it.hi > n->maxHi) n->maxHi = it.hi;
        if (less(it, n->it)) n->l = ins(n->l, it);
        else { assert(less(n->it, it)); n->r = ins(n->r, it); }  // ids unique
        return n;
    }

    Node* del(Node* n, const Interval& it) {
        if (less(it, n->it)) n->l = del(n->l, it);
        else if (less(n->it, it)) n->r = del(n->r, it);
        else if (!n->l) { Node* s = n->r; delete n; return s; }
        else if (!n->r) { Node* s = n->l; delete n; return s; }
        else {                                  // splice out with in-order successor
            Node* s = n->r;
            while (s->l) s = s->l;
            n->it = s->it;
            n->r = del(n->r, n->it);
        }
        n->maxHi = std::max(n->it.hi, std::max(mx(n->l), mx(n->r)));
        return n;
    }

    static Node* find(Node* n, const Interval& it) {
        while (n) {
            if (same(n->it, it)) return n;
            n = less(it, n->it) ? n->l : n->r;
        }
        return nullptr;
    }

    static void walk(const Node* n, int p, std::vector<Interval>& out) {
        if (!n || n->maxHi < p) return;            // no interval in subtree reaches p
        walk(n->l, p, out);
        if (n->it.lo <= p && p <= n->it.hi) out.push_back(n->it);
        if (n->it.lo <= p) walk(n->r, p, out);    // right subtree starts after p
    }

    static void destroy(Node* n) {
        if (!n) return;
        destroy(n->l); destroy(n->r); delete n;
    }
};

using I = IntervalTree::Interval;

static bool has(const std::vector<I>& v, int lo, int hi) {
    for (const I& i : v) if (i.lo == lo && i.hi == hi) return true;
    return false;
}
static I pick(const std::vector<I>& v, int lo) {
    for (const I& i : v) if (i.lo == lo) return i;
    assert(false);
    return I{0, 0, -1};
}

int main() {
    IntervalTree t;

    // ---- empty tree ----
    assert(t.empty() && t.size() == 0);
    assert(t.query(0).empty() && t.query(-9).empty());
    t.erase(I{3, 7, 4242});                 // erase on an empty tree is a no-op
    assert(t.empty());

    // ---- overlaps ----
    t.insert(1, 4); t.insert(3, 6); t.insert(8, 10); t.insert(10, 12); t.insert(5, 5);
    assert(t.size() == 5 && !t.empty());
    { auto v = t.query(2); assert(v.size() == 1 && has(v, 1, 4)); }
    { auto v = t.query(3); assert(v.size() == 2 && has(v, 1, 4) && has(v, 3, 6)); }
    { auto v = t.query(5); assert(v.size() == 2 && has(v, 3, 6) && has(v, 5, 5)); }
    { auto v = t.query(0); assert(v.empty()); }
    { auto v = t.query(13); assert(v.empty()); }

    // ---- touching endpoints (closed intervals) ----
    { auto v = t.query(1);  assert(v.size() == 1 && has(v, 1, 4)); }   // lo == p
    { auto v = t.query(4);  assert(v.size() == 2 && has(v, 1, 4) && has(v, 3, 6)); }
    { auto v = t.query(8);  assert(v.size() == 1 && has(v, 8, 10)); }  // lo == p
    { auto v = t.query(10); assert(v.size() == 2 && has(v, 8, 10) && has(v, 10, 12)); }
    { auto v = t.query(7);  assert(v.empty()); }                       // gap between 6 and 8

    // ---- erase ----
    t.erase(pick(t.query(3), 3));            // removes [3,6]
    assert(t.size() == 4);
    { auto v = t.query(3); assert(v.size() == 1 && has(v, 1, 4)); }
    { auto v = t.query(5); assert(v.size() == 1 && has(v, 5, 5)); }
    t.erase(pick(t.query(1), 1));            // removes [1,4]
    t.erase(pick(t.query(5), 5));            // removes point interval [5,5]
    t.erase(pick(t.query(10), 8));           // removes [8,10] -> [10,12] still touches 10
    { auto v = t.query(10); assert(v.size() == 1 && has(v, 10, 12)); }
    t.erase(pick(t.query(10), 10));
    assert(t.empty() && t.query(10).empty());

    // ---- duplicate intervals coexist; erase by id ----
    IntervalTree d;
    d.insert(2, 5); d.insert(2, 5); d.insert(2, 3);
    assert(d.size() == 3);
    { auto v = d.query(5); assert(v.size() == 2 && v[0].id != v[1].id);
      d.erase(v[0]); assert(d.size() == 2 && d.query(5).size() == 1); }
    assert(has(d.query(2), 2, 3));
    d.clear();
    assert(d.empty() && d.query(2).empty());

    // ---- brute-force cross-check, then erase everything ----
    IntervalTree bt;
    std::vector<I> owned;
    for (int i = 0; i < 40; ++i) {
        int lo = (i * 7) % 50, hi = lo + (i % 5) + 1;
        owned.push_back(I{lo, hi, bt.insert(lo, hi)});
    }
    assert(bt.size() == owned.size());
    for (int p = -1; p <= 56; ++p) {
        std::vector<I> want;
        for (const I& r : owned) if (r.lo <= p && p <= r.hi) want.push_back(r);
        auto got = bt.query(p);
        assert(got.size() == want.size());
        for (std::size_t k = 0; k < got.size(); ++k)
            assert(got[k].lo == want[k].lo && got[k].hi == want[k].hi);
    }
    for (std::size_t k = 0; k < owned.size(); ++k) {
        bt.erase(owned[k]);
        assert(bt.size() == owned.size() - k - 1);
    }
    assert(bt.empty() && bt.query(25).empty());

    std::cout << "all interval-tree tests passed\n";
    return 0;
}
