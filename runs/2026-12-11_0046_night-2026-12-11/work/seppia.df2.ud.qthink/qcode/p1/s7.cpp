// Interval tree: an augmented BST keyed by the left endpoint.
// Each node stores the maximum right endpoint of its subtree, which is used
// to prune queries. Intervals are inclusive: [lo,hi] covers p iff lo <= p <= hi,
// so intervals that only touch a point at an endpoint still match it.
#include <algorithm>
#include <cassert>
#include <climits>
#include <iostream>
#include <random>
#include <vector>

struct Interval {
    long long lo, hi;
};
inline bool operator==(const Interval& a, const Interval& b) { return a.lo == b.lo && a.hi == b.hi; }
inline bool operator!=(const Interval& a, const Interval& b) { return !(a == b); }
inline bool operator<(const Interval& a, const Interval& b) {
    return a.lo < b.lo || (a.lo == b.lo && a.hi < b.hi);
}

struct Node {
    Interval iv;
    long long maxHi;                 // max hi over this subtree
    Node *l, *r;
    explicit Node(Interval i) : iv(i), maxHi(i.hi), l(nullptr), r(nullptr) {}
};

class IntervalTree {
public:
    IntervalTree() = default;
    ~IntervalTree() { destroy(root); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(Interval iv) {
        assert(iv.lo <= iv.hi);
        root = insert(root, iv);
    }

    // Removes one copy of iv. Returns true if such an interval was present.
    bool erase(Interval iv) {
        bool removed = false;
        root = erase(root, iv, removed);
        return removed;
    }

    // All stored intervals covering p, sorted by (lo,hi).
    std::vector<Interval> query(long long p) const {
        std::vector<Interval> out;
        collect(root, p, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    std::size_t size() const { return count; }
    bool empty() const { return count == 0; }

private:
    Node* root = nullptr;
    std::size_t count = 0;

    static long long maxHi(const Node* n) { return n ? n->maxHi : LLONG_MIN; }

    static void destroy(Node* n) {
        if (!n) return;
        destroy(n->l);
        destroy(n->r);
        delete n;
    }

    Node* insert(Node* n, Interval iv) {
        if (!n) { ++count; return new Node(iv); }
        if (iv < n->iv) n->l = insert(n->l, iv);
        else            n->r = insert(n->r, iv);
        n->maxHi = std::max(n->maxHi, iv.hi);
        return n;
    }

    Node* erase(Node* n, const Interval& key, bool& removed) {
        if (!n) return nullptr;
        if (key < n->iv) {
            n->l = erase(n->l, key, removed);
        } else if (n->iv < key) {
            n->r = erase(n->r, key, removed);
        } else {                                  // found an exact match
            if (!removed) --count;                // only the outer call decrements
            removed = true;
            if (!n->l) { Node* r = n->r; delete n; return r; }
            if (!n->r) { Node* l = n->l; delete n; return l; }
            Node* s = n->r;                       // two children: in-order successor
            while (s->l) s = s->l;
            Interval key = s->iv;
            n->iv = key;
            n->r = erase(n->r, key, removed);
        }
        n->maxHi = std::max({n->iv.hi, maxHi(n->l), maxHi(n->r)});
        return n;
    }

    void collect(const Node* n, long long p, std::vector<Interval>& out) const {
        if (!n || n->maxHi < p) return;           // nothing in this subtree reaches p
        collect(n->l, p, out);
        if (n->iv.lo <= p && p <= n->iv.hi) out.push_back(n->iv);
        if (n->iv.lo > p) return;                 // right subtree starts beyond p
        collect(n->r, p, out);
    }
};

static bool contains(const std::vector<Interval>& v, Interval a) {
    return std::find(v.begin(), v.end(), a) != v.end();
}

int main() {
    // ---------- empty tree ----------
    IntervalTree t;
    assert(t.empty());
    assert(t.size() == 0);
    assert(t.query(0).empty());
    assert(t.query(-42).empty());
    assert(!t.erase(Interval{1, 5}));
    assert(t.empty());

    // ---------- basic inserts and queries ----------
    for (Interval iv : std::vector<Interval>{{10, 20}, {5, 7}, {1, 3}, {3, 5}, {15, 30}, {7, 7}, {-9, -9}})
        t.insert(iv);
    assert(t.size() == 7);
    assert(t.query(8).empty());                  // gap between 7 and 10
    assert(t.query(1000).empty());               // right of everything
    assert(t.query(-9).size() == 1);             // degenerate interval
    assert(contains(t.query(-9), {-9, -9}));
    assert(t.query(16).size() == 2);
    assert(contains(t.query(16), {10, 20}) && contains(t.query(16), {15, 30}));
    assert(t.query(12).size() == 1);
    assert(contains(t.query(12), {10, 20}));
    auto r = t.query(20);                        // touching the right endpoint
    assert(r.size() == 2 && r[0] == Interval{10, 20} && r[1] == Interval{15, 30});

    // ---------- touching endpoints ----------
    assert(t.query(3).size() == 2);
    assert(contains(t.query(3), {1, 3}) && contains(t.query(3), {3, 5}));
    assert(t.query(5).size() == 2);
    assert(contains(t.query(5), {3, 5}) && contains(t.query(5), {5, 7}));
    assert(t.query(7).size() == 2);
    assert(contains(t.query(7), {5, 7}) && contains(t.query(7), {7, 7}));

    // ---------- erase ----------
    assert(!t.erase(Interval{4, 4}));            // absent: point-only miss
    assert(!t.erase(Interval{3, 4}));            // absent pair
    assert(t.size() == 7);
    bool ok = t.erase(Interval{7, 7});
    assert(ok && t.size() == 6);
    assert(!t.erase(Interval{7, 7}));            // gone now
    assert(t.query(7).size() == 1 && contains(t.query(7), {5, 7}));
    ok = t.erase(Interval{15, 30});              // node with two children
    assert(ok && t.size() == 5);
    assert(t.query(16).size() == 1 && contains(t.query(16), {10, 20}));
    assert(t.query(25).empty());
    for (Interval iv : std::vector<Interval>{{-9, -9}, {1, 3}, {3, 5}, {5, 7}, {10, 20}}) {
        ok = t.erase(iv);
        assert(ok);
        assert(t.query(iv.lo).empty());          // every remaining interval was removed
        assert(t.query(iv.hi).empty());
    }
    assert(t.empty() && t.size() == 0 && t.query(3).empty());

    // ---------- randomized stress test against a brute-force list ----------
    std::mt19937_64 rng(20240607);
    std::uniform_int_distribution<long long> coord(0, 20);
    IntervalTree rt;
    std::vector<Interval> ref;
    for (int step = 0; step < 5000; ++step) {
        if (ref.empty() || step % 3 != 0) {
            Interval iv{coord(rng), 0};
            iv.hi = iv.lo + coord(rng);
            rt.insert(iv);
            ref.push_back(iv);
        } else {
            std::size_t k = std::uniform_int_distribution<std::size_t>(0, ref.size() - 1)(rng);
            bool done = rt.erase(ref[k]);
            assert(done);
            ref.erase(ref.begin() + static_cast<long>(k));
        }
        assert(rt.size() == ref.size());
        if (step % 101 == 0) {
            long long p = coord(rng);
            std::vector<Interval> got = rt.query(p), want;
            for (const Interval& iv : ref)
                if (iv.lo <= p && p <= iv.hi) want.push_back(iv);
            std::sort(want.begin(), want.end());
            assert(got == want);
        }
    }
    while (!rt.empty()) {
        bool done = rt.erase(ref.back());
        assert(done);
        ref.pop_back();
    }
    assert(ref.empty() && rt.empty());

    std::cout << "All interval-tree tests passed.\n";
    return 0;
}
