#include <algorithm>
#include <cassert>
#include <climits>
#include <cstddef>
#include <iostream>
#include <utility>
#include <vector>

// AVL interval tree keyed by (lo, hi). Each node caches the maximum
// "hi" of its subtree, so a point query can skip whole subtrees.
struct IntervalTree {
    struct Interval {
        int lo, hi;
        Interval(int l, int r) : lo(l), hi(r) {}
    };

    IntervalTree() = default;
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;
    ~IntervalTree() { destroy(root); }

    void insert(int lo, int hi) { assert(lo <= hi); root = insert(root, {lo, hi}); }
    void erase(int lo, int hi) { root = erase(root, {lo, hi}); }
    bool empty() const { return root == nullptr; }
    std::size_t size() const { return sz; }

    // All intervals [lo,hi] with lo <= p <= hi; touching endpoints count.
    std::vector<Interval> query(int p) const {
        std::vector<Interval> out;
        collect(root, p, out);
        return out;
    }

  private:
    struct Node {
        Interval iv;
        int maxHi, h;
        Node *lc, *rc;
        explicit Node(const Interval& i) : iv(i), maxHi(i.hi), h(1), lc(nullptr), rc(nullptr) {}
    };
    Node* root = nullptr;
    std::size_t sz = 0;

    static int hgt(Node* n) { return n ? n->h : 0; }
    static int mx(Node* n) { return n ? n->maxHi : INT_MIN; }
    static void pull(Node* n) {
        n->h = 1 + std::max(hgt(n->lc), hgt(n->rc));
        n->maxHi = std::max(n->iv.hi, std::max(mx(n->lc), mx(n->rc)));
    }
    static int bf(Node* n) { return hgt(n->lc) - hgt(n->rc); }
    static bool less(const Interval& a, const Interval& b) {
        return a.lo < b.lo || (a.lo == b.lo && a.hi < b.hi);
    }

    Node* rotRight(Node* y) {
        Node* x = y->lc; y->lc = x->rc; x->rc = y; pull(y); pull(x); return x;
    }
    Node* rotLeft(Node* x) {
        Node* y = x->rc; x->rc = y->lc; y->lc = x; pull(x); pull(y); return y;
    }
    Node* rebalance(Node* n) {
        pull(n);
        if (bf(n) > 1) {
            if (bf(n->lc) < 0) n->lc = rotLeft(n->lc);
            return rotRight(n);
        }
        if (bf(n) < -1) {
            if (bf(n->rc) > 0) n->rc = rotRight(n->rc);
            return rotLeft(n);
        }
        return n;
    }

    Node* insert(Node* n, const Interval& iv) {
        if (!n) { ++sz; return new Node(iv); }
        if (less(iv, n->iv)) n->lc = insert(n->lc, iv);
        else if (less(n->iv, iv)) n->rc = insert(n->rc, iv);
        else return n;                     // exact duplicate ignored
        return rebalance(n);
    }

    Node* erase(Node* n, const Interval& iv) {
        if (!n) return nullptr;
        if (less(iv, n->iv)) n->lc = erase(n->lc, iv);
        else if (less(n->iv, iv)) n->rc = erase(n->rc, iv);
        else if (!n->lc) { Node* r = n->rc; delete n; --sz; return r; }
        else if (!n->rc) { Node* l = n->lc; delete n; --sz; return l; }
        else {
            Node* s = n->rc;               // in-order successor takes the slot
            while (s->lc) s = s->lc;
            n->iv = s->iv;
            n->rc = erase(n->rc, s->iv);
        }
        return rebalance(n);
    }

    void collect(Node* n, int p, std::vector<Interval>& out) const {
        if (!n || mx(n) < p) return;       // no interval here reaches p
        collect(n->lc, p, out);
        if (n->iv.lo <= p && n->iv.hi >= p) out.push_back(n->iv);
        collect(n->rc, p, out);
    }

    void destroy(Node* n) {
        if (n) { destroy(n->lc); destroy(n->rc); delete n; }
    }
};

using PP = std::vector<std::pair<int, int>>;

static PP asPairs(const std::vector<IntervalTree::Interval>& v) {
    PP out;
    for (const auto& i : v) out.emplace_back(i.lo, i.hi);
    std::sort(out.begin(), out.end());
    return out;
}

int main() {
    // Empty tree.
    IntervalTree e;
    assert(e.empty() && e.size() == 0);
    assert(e.query(0).empty());
    e.erase(1, 5);                         // no-op, must not crash
    assert(e.empty() && e.size() == 0);

    IntervalTree t;
    t.insert(1, 5); t.insert(2, 3); t.insert(6, 10); t.insert(5, 5);
    t.insert(0, 0); t.insert(1, 1); t.insert(7, 9);
    t.insert(1, 5);                        // duplicate ignored
    assert(t.size() == 7 && !t.empty());

    // Overlaps and touching endpoints (p == lo or p == hi still counts).
    assert(asPairs(t.query(3))  == (PP{{1, 5}, {2, 3}}));
    assert(asPairs(t.query(5))  == (PP{{1, 5}, {5, 5}}));
    assert(asPairs(t.query(0))  == (PP{{0, 0}}));
    assert(asPairs(t.query(10)) == (PP{{6, 10}}));
    assert(asPairs(t.query(8))  == (PP{{6, 10}, {7, 9}}));
    assert(asPairs(t.query(-1)) == PP{});
    assert(asPairs(t.query(11)) == PP{});

    // Erase (including a missing key), down to an empty tree.
    t.erase(1, 5);
    assert(t.size() == 6);
    assert(asPairs(t.query(3)) == (PP{{2, 3}}));
    assert(asPairs(t.query(5)) == (PP{{5, 5}}));
    t.erase(42, 42);                       // not present: size unchanged
    assert(t.size() == 6);
    t.erase(0, 0); t.erase(7, 9); t.erase(2, 3);
    assert(t.size() == 3);
    assert(asPairs(t.query(3)).empty());
    t.erase(1, 1); t.erase(5, 5); t.erase(6, 10);
    assert(t.empty() && t.size() == 0);
    assert(t.query(5).empty());

    // Bulk check against brute force (exercises rebalancing + pruning).
    IntervalTree big;
    std::vector<IntervalTree::Interval> src;
    for (int i = 0; i < 200; ++i) {
        int lo = (i * 37) % 500;
        src.emplace_back(lo, lo + (i % 13) + 1);
        big.insert(lo, src.back().hi);
    }
    auto brute = [](const std::vector<IntervalTree::Interval>& v, int p) {
        PP expect;
        for (const auto& iv : v)
            if (iv.lo <= p && p <= iv.hi) expect.emplace_back(iv.lo, iv.hi);
        std::sort(expect.begin(), expect.end());
        return expect;
    };
    assert(big.size() == 200);
    for (int p = -2; p < 520; ++p) assert(asPairs(big.query(p)) == brute(src, p));
    std::vector<IntervalTree::Interval> keep;
    for (std::size_t i = 0; i < src.size(); ++i) {
        if (i % 3 == 0) big.erase(src[i].lo, src[i].hi);
        else keep.push_back(src[i]);
    }
    assert(big.size() == keep.size());
    for (int p = 0; p < 520; ++p) assert(asPairs(big.query(p)) == brute(keep, p));

    std::cout << "All tests passed.\n";
}
