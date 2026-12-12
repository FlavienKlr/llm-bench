// Interval tree: an augmented BST keyed by (lo, hi, id) storing closed intervals.
// Supports insert, erase, "all intervals covering point p" and range queries.
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <iostream>
#include <tuple>
#include <vector>

struct Interval {
    int lo = 0, hi = 0, id = -1;  // id makes otherwise equal intervals distinct
    bool operator<(const Interval& o) const { return std::tie(lo, hi, id) < std::tie(o.lo, o.hi, o.id); }
    bool operator==(const Interval& o) const { return !(*this < o) && !(o < *this); }
    bool covers(int p) const { return lo <= p && p <= hi; }          // p inside [lo,hi]
    bool hits(int a, int b) const { return lo <= b && a <= hi; }     // meets [a,b]
};

namespace {
struct Node {
    Interval iv;
    int minLo, maxHi;                 // aggregates over the whole subtree
    Node *left = nullptr, *right = nullptr;
    explicit Node(const Interval& i) : iv(i), minLo(i.lo), maxHi(i.hi) {}
    void pull() {
        minLo = iv.lo; maxHi = iv.hi;
        if (left)  { minLo = std::min(minLo, left->minLo);  maxHi = std::max(maxHi, left->maxHi); }
        if (right) { minLo = std::min(minLo, right->minLo); maxHi = std::max(maxHi, right->maxHi); }
    }
};
int g_id = 0;
Interval mk(int lo, int hi) { return Interval{lo, hi, g_id++}; }
bool sameSet(std::vector<Interval> a, std::vector<Interval> b) {  // multiset comparison
    std::sort(a.begin(), a.end()); std::sort(b.begin(), b.end()); return a == b;
}
}  // namespace

class IntervalTree {
public:
    IntervalTree() = default;
    ~IntervalTree() { clear(); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    bool insert(Interval iv) {                       // false if an equal interval exists
        bool added = false;
        root_ = insertRec(root_, iv, added);
        if (added) ++size_;
        return added;
    }
    bool erase(const Interval& iv) {                 // removes one matching interval
        bool removed = false;
        root_ = eraseRec(root_, iv, removed);
        if (removed) --size_;
        return removed;
    }
    std::vector<Interval> queryPoint(int p) const { std::vector<Interval> o; pointRec(root_, p, o); return o; }
    std::vector<Interval> queryRange(int lo, int hi) const {
        assert(lo <= hi); std::vector<Interval> o; rangeRec(root_, lo, hi, o); return o;
    }
    std::size_t size() const { return size_; }
    bool empty() const { return size_ == 0; }
    void clear() { destroy(root_); root_ = nullptr; size_ = 0; }

private:
    Node* root_ = nullptr;
    std::size_t size_ = 0;

    static Node* insertRec(Node* n, const Interval& iv, bool& added) {
        if (!n) { added = true; return new Node(iv); }
        if (iv == n->iv) return n;                   // duplicate key: tree unchanged
        if (iv < n->iv) n->left = insertRec(n->left, iv, added);
        else n->right = insertRec(n->right, iv, added);
        n->pull();
        return n;
    }
    static Node* eraseRec(Node* n, const Interval& iv, bool& removed) {
        if (!n) return nullptr;
        if (iv < n->iv) n->left = eraseRec(n->left, iv, removed);
        else if (n->iv < iv) n->right = eraseRec(n->right, iv, removed);
        else {
            removed = true;
            if (!n->left) { Node* x = n->right; delete n; n = x; }
            else if (!n->right) { Node* x = n->left; delete n; n = x; }
            else {                                   // two children: splice out predecessor
                Node* pred = n->left;
                while (pred->right) pred = pred->right;
                n->iv = pred->iv;
                bool dummy = false;
                n->left = eraseRec(n->left, pred->iv, dummy);
                assert(dummy);
            }
        }
        if (n) n->pull();                            // rebuild min/max on the way up
        return n;
    }
    static void pointRec(const Node* n, int p, std::vector<Interval>& out) {
        if (!n || n->maxHi < p) return;              // nothing in subtree reaches p
        if (n->left && n->left->minLo <= p) pointRec(n->left, p, out);
        if (n->iv.covers(p)) out.push_back(n->iv);
        if (n->right && n->right->minLo <= p) pointRec(n->right, p, out);
    }
    static void rangeRec(const Node* n, int lo, int hi, std::vector<Interval>& out) {
        if (!n || n->maxHi < lo) return;
        if (n->left && n->left->minLo <= hi) rangeRec(n->left, lo, hi, out);
        if (n->iv.hits(lo, hi)) out.push_back(n->iv);
        if (n->right && n->right->minLo <= hi) rangeRec(n->right, lo, hi, out);
    }
    static void destroy(Node* n) {
        if (!n) return;
        destroy(n->left); destroy(n->right); delete n;
    }
};

int main() {
    // ---- empty tree ----
    IntervalTree t;
    assert(t.empty() && t.size() == 0);
    assert(t.queryPoint(42).empty() && t.queryRange(-10, 10).empty());
    assert(!t.erase(Interval{1, 2, 1000}) && t.empty());

    // ---- insert and point queries ----
    Interval a = mk(1, 3), b = mk(2, 6), c = mk(3, 3), d = mk(7, 9), e = mk(0, 10);
    assert(t.insert(a) && t.insert(b) && t.insert(c) && t.insert(d) && t.insert(e));
    assert(!t.insert(a) && t.size() == 5);
    assert(sameSet(t.queryPoint(-1), {}));
    assert(sameSet(t.queryPoint(1), {a, e}));
    assert(sameSet(t.queryPoint(2), {a, b, e}));
    assert(sameSet(t.queryPoint(3), {a, b, c, e}));
    assert(sameSet(t.queryPoint(7), {d, e}) && sameSet(t.queryPoint(10), {e}));
    assert(sameSet(t.queryPoint(11), {}));

    // ---- intervals that only touch at a point ----
    IntervalTree touch;
    Interval p1 = mk(1, 3), p2 = mk(3, 5), p3 = mk(5, 8);
    touch.insert(p1); touch.insert(p2); touch.insert(p3);
    assert(sameSet(touch.queryPoint(3), {p1, p2}));
    assert(sameSet(touch.queryPoint(5), {p2, p3}));
    assert(sameSet(touch.queryPoint(0), {}) && sameSet(touch.queryPoint(9), {}));
    assert(sameSet(touch.queryRange(3, 5), {p1, p2, p3}));

    // ---- range queries ----
    assert(sameSet(t.queryRange(4, 6), {b, e}));
    assert(sameSet(t.queryRange(6, 7), {b, d, e}));
    assert(t.queryRange(11, 20).empty());
    assert(sameSet(t.queryRange(-100, 100), {a, b, c, d, e}));

    // ---- erase ----
    assert(t.erase(c));
    assert(t.size() == 4 && !t.erase(c));
    assert(sameSet(t.queryPoint(3), {a, b, e}));
    assert(t.erase(a) && t.erase(e) && t.erase(b) && t.erase(d));
    assert(t.empty() && t.queryPoint(3).empty() && t.queryRange(-9, 9).empty());

    // ---- erase a node with two children (the root) ----
    IntervalTree u;
    Interval c0 = mk(-5, 5), c1 = mk(-8, -6), c2 = mk(6, 8), c3 = mk(-7, -4), c4 = mk(4, 9);
    for (Interval iv : {c0, c1, c2, c3, c4}) u.insert(iv);
    assert(u.size() == 5 && sameSet(u.queryPoint(-5), {c0, c3}));
    assert(u.erase(c0));
    assert(u.size() == 4 && sameSet(u.queryPoint(-5), {c3}) && sameSet(u.queryPoint(5), {c4}));
    assert(sameSet(u.queryPoint(0), {}) && sameSet(u.queryPoint(-8), {c1}));
    assert(sameSet(u.queryRange(-6, -5), {c1, c3}));

    // ---- duplicates and clear ----
    IntervalTree v;
    assert(v.insert(c4) && !v.insert(c4) && v.size() == 1);
    assert(sameSet(v.queryPoint(4), {c4}) && sameSet(v.queryPoint(9), {c4}));
    v.clear();
    assert(v.empty() && v.queryPoint(6).empty());

    // ---- randomized cross-check against brute force ----
    IntervalTree r;
    std::vector<Interval> all;
    unsigned s = 12345u;
    for (int i = 0; i < 2000; ++i) {
        s = s * 1664525u + 1013904223u;
        int lo = int(s % 50), w = int((s / 50) % 7);
        Interval iv = mk(lo, lo + w);
        if (r.insert(iv)) all.push_back(iv);
        if (i % 5 == 4 && !all.empty()) {
            s = s * 1664525u + 1013904223u;
            std::size_t k = s % all.size();
            if (r.erase(all[k])) all.erase(all.begin() + std::ptrdiff_t(k));
        }
    }
    assert(r.size() == all.size());
    for (int p = -5; p <= 60; ++p) {
        std::vector<Interval> brute;
        for (const Interval& iv : all) if (iv.covers(p)) brute.push_back(iv);
        assert(sameSet(r.queryPoint(p), brute));
        std::vector<Interval> rng;
        for (const Interval& iv : all) if (iv.hits(p, p + 3)) rng.push_back(iv);
        assert(sameSet(r.queryRange(p, p + 3), rng));
    }
    std::cout << "all tests passed\n";
}
