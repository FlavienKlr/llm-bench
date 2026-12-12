// Interval tree: insert / erase / query (all intervals overlapping a point).
// Backed by a treap keyed by (lo, hi, tag): the tag keeps keys unique so that
// duplicate intervals can coexist (multiset semantics).  Every node caches
// maxHi = the largest right endpoint inside its subtree, which lets a query
// prune whole subtrees that cannot reach the queried point.
// Closed-interval semantics: [lo,hi] hits point p  <=>  lo <= p && p <= hi.
#include <algorithm>
#include <cassert>
#include <climits>
#include <cstddef>
#include <random>
#include <vector>

struct Interval { int lo, hi; };
inline bool operator<(Interval a, Interval b) { return a.lo != b.lo ? a.lo < b.lo : a.hi < b.hi; }
inline bool operator==(Interval a, Interval b) { return a.lo == b.lo && a.hi == b.hi; }

class IntervalTree {
    struct Node {
        int lo, hi, maxHi;          // interval + cached max right end of subtree
        unsigned tag, pr;           // uniqueness tag (key = (lo,hi,tag)), priority
        Node *l, *r;
        Node(int a, int b, unsigned t, unsigned p)
            : lo(a), hi(b), maxHi(b), tag(t), pr(p), l(nullptr), r(nullptr) {}
    };
    Node* root_ = nullptr;
    std::size_t sz_ = 0;
    unsigned nextTag_ = 1;
    std::mt19937 rng_{0x5eedu};

    static int mx(const Node* n) { return n ? n->maxHi : INT_MIN; }
    static void pull(Node* n) { n->maxHi = std::max(n->hi, std::max(mx(n->l), mx(n->r))); }
    static bool before(int lo, int hi, unsigned tag, const Node* n) {  // key < key(n)?
        if (lo != n->lo) return lo < n->lo;
        if (hi != n->hi) return hi < n->hi;
        return tag < n->tag;
    }
    // a <- keys < (lo,hi,tag);  b <- keys >= (lo,hi,tag)
    static void split(Node* n, int lo, int hi, unsigned tag, Node*& a, Node*& b) {
        if (!n) { a = b = nullptr; return; }
        Node* t = nullptr;
        if (before(lo, hi, tag, n)) { split(n->r, lo, hi, tag, t, b); n->r = t; pull(n); a = n; }
        else                        { split(n->l, lo, hi, tag, a, t); n->l = t; pull(n); b = n; }
    }
    static Node* merge(Node* a, Node* b) {              // every key of a < every key of b
        if (!a) return b;
        if (!b) return a;
        if (a->pr > b->pr) { a->r = merge(a->r, b); pull(a); return a; }
        b->l = merge(a, b->l); pull(b); return b;
    }
    static bool drop(Node*& n, int lo, int hi) {        // remove one copy of [lo,hi]
        if (!n) return false;
        if (n->lo == lo && n->hi == hi) { Node* d = n; n = merge(d->l, d->r); delete d; return true; }
        if (lo < n->lo || (lo == n->lo && hi < n->hi)) return drop(n->l, lo, hi);
        return drop(n->r, lo, hi);
    }
    static void collect(const Node* n, int p, std::vector<Interval>& out) {
        if (!n || n->maxHi < p) return;                 // nothing in subtree reaches p
        collect(n->l, p, out);
        if (n->lo <= p && n->hi >= p) out.push_back(Interval{n->lo, n->hi});
        if (n->lo <= p) collect(n->r, p, out);          // else all right keys have lo > p
    }
    static void kill(Node* n) { if (n) { kill(n->l); kill(n->r); delete n; } }
public:
    IntervalTree() = default;
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;
    ~IntervalTree() { kill(root_); }

    void insert(int lo, int hi) {                       // O(log n) expected
        assert(lo <= hi);
        Node* n = new Node(lo, hi, nextTag_++, static_cast<unsigned>(rng_()));
        Node *a = nullptr, *b = nullptr;
        split(root_, n->lo, n->hi, n->tag, a, b);
        root_ = merge(merge(a, n), b);
        ++sz_;
    }
    void insert(Interval x) { insert(x.lo, x.hi); }
    bool erase(int lo, int hi) {                        // false if not present
        if (!drop(root_, lo, hi)) return false;
        --sz_;
        return true;
    }
    void query(int p, std::vector<Interval>& out) const { collect(root_, p, out); }  // appends
    std::size_t size() const { return sz_; }
    bool empty() const { return sz_ == 0; }
    void clear() { kill(root_); root_ = nullptr; sz_ = 0; }
};

typedef std::vector<Interval> V;
static Interval iv(int lo, int hi) { return Interval{lo, hi}; }
static V hits(const IntervalTree& t, int p) {           // sorted result
    V out;
    t.query(p, out);
    std::sort(out.begin(), out.end());
    return out;
}

int main() {
    IntervalTree t;
    // ---- empty tree ----
    assert(t.empty() && t.size() == 0);
    assert(hits(t, 0).empty());
    assert(!t.erase(1, 4));

    // ---- overlaps, including touching endpoints ----
    t.insert(1, 5); t.insert(3, 4); t.insert(6, 10);
    t.insert(2, 2); t.insert(-5, -1); t.insert(5, 5);
    assert(t.size() == 6);
    assert(hits(t, 4)  == (V{iv(1, 5), iv(3, 4)}));   // strictly inside two
    assert(hits(t, 2)  == (V{iv(1, 5), iv(2, 2)}));   // touches a degenerate one
    assert(hits(t, -1) == (V{iv(-5, -1)}));           // p == hi
    assert(hits(t, 0).empty());                       // gap between -1 and 1
    assert(hits(t, 5)  == (V{iv(1, 5), iv(5, 5)}));   // p == hi and p == lo == hi
    assert(hits(t, 6)  == (V{iv(6, 10)}));            // p == lo
    assert(hits(t, 11).empty());                      // one past the last hi

    // ---- erase ----
    assert(t.erase(1, 5));
    assert(t.size() == 5);
    assert(hits(t, 4) == (V{iv(3, 4)}));
    assert(!t.erase(1, 5));                           // already removed
    assert(!t.erase(0, 0));                           // never inserted
    assert(t.erase(6, 10) && t.erase(-5, -1));
    t.erase(3, 4); t.erase(2, 2); t.erase(5, 5);
    assert(t.empty() && t.size() == 0 && hits(t, 4).empty());

    // ---- duplicate intervals, then clear() ----
    IntervalTree d;
    d.insert(2, 7); d.insert(2, 7); d.insert(2, 9);
    assert(d.size() == 3);
    assert(hits(d, 5) == (V{iv(2, 7), iv(2, 7)}));
    assert(d.erase(2, 7));
    assert(hits(d, 5) == (V{iv(2, 7)}));
    assert(hits(d, 8) == (V{iv(2, 9)}));
    assert(d.erase(2, 7));
    assert(hits(d, 7) == (V{iv(2, 9)}) && !d.erase(2, 7));
    d.clear();
    assert(d.empty() && d.size() == 0 && hits(d, 5).empty());

    // ---- randomized stress against a brute-force list ----
    std::mt19937 g(20240607u);
    for (int round = 0; round < 15; ++round) {
        IntervalTree s;
        V live;
        for (int i = 0; i < 250; ++i) {
            int a = (int)(g() % 201) - 100, b = a + (int)(g() % 41);
            s.insert(a, b);
            live.push_back(iv(a, b));
        }
        assert(s.size() == live.size());
        for (int k = 0; k < 25; ++k) {
            int p = (int)(g() % 280) - 140;
            V expect;
            for (const Interval& x : live)
                if (x.lo <= p && p <= x.hi) expect.push_back(x);
            std::sort(expect.begin(), expect.end());
            assert(hits(s, p) == expect);
        }
        V doomed;                                     // erase every second entry
        for (std::size_t i = 0; i < live.size(); i += 2) doomed.push_back(live[i]);
        for (const Interval& x : doomed) {
            assert(s.erase(x.lo, x.hi));
            live.erase(std::find(live.begin(), live.end(), x));
        }
        assert(s.size() == live.size() && !s.empty());
        for (int k = 0; k < 25; ++k) {
            int p = (int)(g() % 280) - 140;
            V expect;
            for (const Interval& x : live)
                if (x.lo <= p && p <= x.hi) expect.push_back(x);
            std::sort(expect.begin(), expect.end());
            assert(hits(s, p) == expect);
        }
    }
    return 0;   // every assertion held
}
