// Interval tree (treap keyed by (lo,hi), augmented with subtree max hi).
// Closed intervals: point p overlaps [lo,hi] iff lo <= p <= hi.
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdio>
#include <random>
#include <vector>

namespace itree {

struct Interval {
    int lo, hi;
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

class IntervalTree {
    struct Node { int lo, hi, maxHi; unsigned pri; Node *l, *r; };
public:
    IntervalTree() = default;
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;
    ~IntervalTree() { clear(); }
    bool insert(int lo, int hi) {
        assert(lo <= hi);
        if (contains(lo, hi)) return false;            // duplicates rejected
        Node* n = new Node{lo, hi, hi, rng_(), nullptr, nullptr};
        Node *a = nullptr, *b = nullptr;
        splitLess(root_, lo, hi, a, b);                // a < k, b >= k
        root_ = merge(merge(a, n), b);
        ++size_;
        return true;
    }
    bool erase(int lo, int hi) {
        Node *a = nullptr, *b = nullptr, *eq = nullptr, *c = nullptr;
        splitLess(root_, lo, hi, a, b);                // a < k, b >= k
        splitLessEq(b, lo, hi, eq, c);                 // eq == k, c > k
        if (!eq) return false;
        root_ = merge(a, c);
        destroy(eq);                                   // exactly one node
        --size_;
        return true;
    }
    std::vector<Interval> queryPoint(int p) const {    // ascending (lo,hi) order
        std::vector<Interval> out;
        collect(root_, p, out);
        return out;
    }
    bool empty() const { return root_ == nullptr; }
    std::size_t size() const { return size_; }
    void clear() { destroy(root_); root_ = nullptr; size_ = 0; }
private:
    Node* root_ = nullptr;
    std::size_t size_ = 0;
    std::mt19937 rng_{0x9E3779B9u};
    static bool less(int a, int b, int c, int d) { return a < c || (a == c && b < d); }
    static void pull(Node* n) {
        int m = n->hi;
        if (n->l) m = std::max(m, n->l->maxHi);
        if (n->r) m = std::max(m, n->r->maxHi);
        n->maxHi = m;
    }
    static Node* merge(Node* a, Node* b) {
        if (!a) return b;
        if (!b) return a;
        if (a->pri > b->pri) { a->r = merge(a->r, b); pull(a); return a; }
        b->l = merge(a, b->l); pull(b); return b;
    }
    static void splitLess(Node* t, int lo, int hi, Node*& a, Node*& b) {
        if (!t) { a = b = nullptr; return; }
        if (less(t->lo, t->hi, lo, hi)) { splitLess(t->r, lo, hi, t->r, b); pull(t); a = t; }
        else { splitLess(t->l, lo, hi, a, t->l); pull(t); b = t; }
    }
    static void splitLessEq(Node* t, int lo, int hi, Node*& a, Node*& b) {
        if (!t) { a = b = nullptr; return; }
        if (less(t->lo, t->hi, lo, hi) || (t->lo == lo && t->hi == hi)) {
            splitLessEq(t->r, lo, hi, t->r, b); pull(t); a = t;
        } else { splitLessEq(t->l, lo, hi, a, t->l); pull(t); b = t; }
    }
    bool contains(int lo, int hi) const {
        const Node* t = root_;
        while (t) {
            if (t->lo == lo && t->hi == hi) return true;
            t = less(lo, hi, t->lo, t->hi) ? t->l : t->r;
        }
        return false;
    }
    void collect(const Node* t, int p, std::vector<Interval>& out) const {
        if (!t || t->maxHi < p) return;                // nothing here reaches p
        collect(t->l, p, out);
        if (t->lo <= p && p <= t->hi) out.push_back(Interval{t->lo, t->hi});
        if (t->lo <= p) collect(t->r, p, out);         // right only if lo <= p possible
    }
    static void destroy(Node* t) {
        if (!t) return;
        destroy(t->l); destroy(t->r); delete t;
    }
};

}  // namespace itree

using itree::Interval;
using itree::IntervalTree;
using V = std::vector<Interval>;

static void testEmptyTree() {
    IntervalTree t;
    assert(t.empty() && t.size() == 0);
    assert(t.queryPoint(0).empty() && t.queryPoint(-7).empty());
    assert(!t.erase(1, 4));
    t.clear();
    assert(t.empty() && t.size() == 0);
}

static void testOverlapsAndTouchingEndpoints() {
    IntervalTree t;
    for (Interval iv : V{{0, 0}, {1, 5}, {2, 3}, {5, 7}, {6, 10}, {10, 10}})
        assert(t.insert(iv.lo, iv.hi));
    assert(t.size() == 6 && !t.insert(1, 5) && t.size() == 6);   // duplicate rejected
    assert((t.queryPoint(3) == V{{1, 5}, {2, 3}}));              // proper overlap
    assert((t.queryPoint(4) == V{{1, 5}}));                      // single hit
    assert((t.queryPoint(5) == V{{1, 5}, {5, 7}}));              // touching endpoints
    assert((t.queryPoint(6) == V{{5, 7}, {6, 10}}));             // touching endpoints
    assert((t.queryPoint(0) == V{{0, 0}, {1, 5}}));              // zero-length interval
    assert((t.queryPoint(10) == V{{6, 10}, {10, 10}}));
    assert((t.queryPoint(8) == V{{6, 10}}));
    assert(t.queryPoint(-1).empty() && t.queryPoint(11).empty()); // outside everything
}

static void testErase() {
    IntervalTree t;
    for (Interval iv : V{{0, 0}, {1, 5}, {2, 3}, {5, 7}, {6, 10}, {10, 10}})
        assert(t.insert(iv.lo, iv.hi));
    assert(t.erase(2, 3) && t.size() == 5);
    assert((t.queryPoint(3) == V{{1, 5}}));
    assert((t.queryPoint(5) == V{{1, 5}, {5, 7}}));
    assert(!t.erase(2, 3) && !t.erase(4, 5));                     // already gone / absent
    for (Interval iv : V{{0, 0}, {1, 5}, {5, 7}, {6, 10}, {10, 10}})
        assert(t.erase(iv.lo, iv.hi));
    assert(t.empty() && t.size() == 0);
    for (int p = -3; p <= 13; ++p) assert(t.queryPoint(p).empty());
    assert(!t.erase(6, 10));
    assert(t.insert(1, 5) && t.insert(6, 10) && t.erase(6, 10));
    assert(t.queryPoint(7).empty() && (t.queryPoint(4) == V{{1, 5}}));
}

static void testRandomizedAgainstBruteForce() {
    std::mt19937 rng(20240607u);
    IntervalTree t;
    V ref;
    std::uniform_int_distribution<int> coord(0, 40), pick(0, 2);
    for (int step = 0; step < 3000; ++step) {
        int lo = coord(rng);
        Interval iv{lo, lo + coord(rng)};
        int a = pick(rng);
        if (a == 0) {
            if (t.insert(iv.lo, iv.hi)) ref.push_back(iv);
        } else if (a == 1) {
            auto it = std::find(ref.begin(), ref.end(), iv);
            assert(t.erase(iv.lo, iv.hi) == (it != ref.end()));
            if (it != ref.end()) ref.erase(it);
        } else {
            int p = coord(rng);
            V expect;
            for (Interval e : ref)
                if (e.lo <= p && p <= e.hi) expect.push_back(e);
            std::sort(expect.begin(), expect.end(), [](Interval x, Interval y) {
                return x.lo != y.lo ? x.lo < y.lo : x.hi < y.hi;
            });
            assert(t.queryPoint(p) == expect);
        }
    }
    assert(t.size() == ref.size());
}

int main() {
    testEmptyTree();
    testOverlapsAndTouchingEndpoints();
    testErase();
    testRandomizedAgainstBruteForce();
    std::puts("all interval-tree tests passed");
    return 0;
}
