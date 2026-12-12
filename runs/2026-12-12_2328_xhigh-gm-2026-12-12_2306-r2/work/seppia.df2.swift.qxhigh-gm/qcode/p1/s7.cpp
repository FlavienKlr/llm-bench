// Interval tree (AVL, augmented with per-subtree max-high) over half-open
// intervals [lo, hi). A point p overlaps [lo, hi) iff lo <= p < hi, so an
// endpoint merely touching p (p == hi) does NOT count as an overlap.
// insert ignores duplicates; erase(lo, hi) removes exactly one interval.
#include <algorithm>
#include <cassert>
#include <climits>
#include <random>
#include <tuple>
#include <vector>

struct Interval { int lo, hi; };
inline bool operator==(Interval a, Interval b) { return a.lo == b.lo && a.hi == b.hi; }
inline bool operator<(Interval a, Interval b) { return std::tie(a.lo, a.hi) < std::tie(b.lo, b.hi); }

class IntervalTree {
    struct Node {
        int lo, hi, maxHi, h;
        Node *l, *r;
        explicit Node(int a, int b) : lo(a), hi(b), maxHi(b), h(1), l(nullptr), r(nullptr) {}
    };
    Node* root_ = nullptr;
    static int H(const Node* n) { return n ? n->h : 0; }
    static int MH(const Node* n) { return n ? n->maxHi : INT_MIN; }
    static void upd(Node* n) {
        n->h = 1 + std::max(H(n->l), H(n->r));
        n->maxHi = std::max(n->hi, std::max(MH(n->l), MH(n->r)));
    }
    static Node* rotR(Node* y) { Node* x = y->l; y->l = x->r; upd(y); x->r = y; upd(x); return x; }
    static Node* rotL(Node* x) { Node* y = x->r; x->r = y->l; upd(x); y->l = x; upd(y); return y; }
    static Node* rebal(Node* n) {
        int bf = H(n->l) - H(n->r);
        if (bf > 1) {
            if (H(n->l->l) >= H(n->l->r)) return rotR(n);
            n->l = rotL(n->l); return rotR(n);
        }
        if (bf < -1) {
            if (H(n->r->r) >= H(n->r->l)) return rotL(n);
            n->r = rotR(n->r); return rotL(n);
        }
        return n;
    }
    Node* ins(Node* n, int lo, int hi) {
        if (!n) return new Node(lo, hi);
        if (Interval{lo, hi} < Interval{n->lo, n->hi}) n->l = ins(n->l, lo, hi);
        else if (Interval{n->lo, n->hi} < Interval{lo, hi}) n->r = ins(n->r, lo, hi);
        else return n;  // duplicate interval: ignore
        upd(n); return rebal(n);
    }
    Node* del(Node* n, int lo, int hi, bool& found) {
        if (!n) { found = false; return nullptr; }
        if (Interval{lo, hi} < Interval{n->lo, n->hi}) n->l = del(n->l, lo, hi, found);
        else if (Interval{n->lo, n->hi} < Interval{lo, hi}) n->r = del(n->r, lo, hi, found);
        else {
            found = true;
            if (!n->l) { Node* r = n->r; delete n; return r; }
            if (!n->r) { Node* l = n->l; delete n; return l; }
            Node* s = n->r; while (s->l) s = s->l;
            n->lo = s->lo; n->hi = s->hi;
            n->r = del(n->r, s->lo, s->hi, found);
        }
        upd(n); return rebal(n);
    }
    void qs(const Node* n, int p, std::vector<Interval>& out) const {
        if (!n || n->maxHi <= p) return;  // every interval in subtree ends at or before p
        qs(n->l, p, out);
        if (n->lo <= p && p < n->hi) out.push_back(Interval{n->lo, n->hi});
        qs(n->r, p, out);
    }
    static void freeAll(Node* n) { if (n) { freeAll(n->l); freeAll(n->r); delete n; } }
public:
    IntervalTree() = default;
    ~IntervalTree() { freeAll(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;
    void insert(int lo, int hi) { assert(lo < hi); root_ = ins(root_, lo, hi); }
    bool erase(int lo, int hi) { bool f = false; root_ = del(root_, lo, hi, f); return f; }
    std::vector<Interval> queryPoint(int p) const { std::vector<Interval> out; qs(root_, p, out); return out; }
    bool empty() const { return root_ == nullptr; }
};

int main() {
    IntervalTree t;
    assert(t.empty());
    assert(t.queryPoint(0).empty());  // query on empty tree
    assert(!t.erase(1, 2));           // erase from empty tree
    for (auto iv : {Interval{1,5}, Interval{2,3}, Interval{6,9}, Interval{10,12}, Interval{0,2}, Interval{4,8}})
        t.insert(iv.lo, iv.hi);
    assert(!t.empty());
    auto q = t.queryPoint(4);
    assert(q.size() == 2 && q[0].lo == 1 && q[1].lo == 4);   // [1,5), [4,8)
    q = t.queryPoint(2);
    assert(q.size() == 2 && q[0].lo == 1 && q[1].lo == 2);   // [0,2) ends exactly at 2: no overlap
    assert(t.queryPoint(0).size() == 1);                     // [0,2) starts at 0: overlap
    q = t.queryPoint(5);
    assert(q.size() == 1 && q[0].lo == 4);                   // [1,5) ends exactly at 5: no overlap
    assert(t.queryPoint(12).empty());                        // past every hi
    assert(t.queryPoint(-1).empty());
    assert(t.erase(4, 8)); assert(!t.erase(4, 8)); assert(!t.erase(100, 200));
    q = t.queryPoint(4);
    assert(q.size() == 1 && q[0].lo == 1);                   // after erase
    // Stress: compare against brute force, with interleaved erases.
    std::mt19937 rng(12345);
    std::vector<Interval> live;
    for (int i = 0; i < 300; i++) {
        int lo = (int)(rng() % 100), len = 1 + (int)(rng() % 20);
        t.insert(lo, lo + len); live.push_back(Interval{lo, lo + len});
    }
    std::sort(live.begin(), live.end());
    live.erase(std::unique(live.begin(), live.end()), live.end());  // insert ignored duplicates
    for (int it = 0; it < 200; it++) {
        int p = (int)(rng() % 130) - 5;
        std::vector<Interval> want;
        for (auto iv : live) if (iv.lo <= p && p < iv.hi) want.push_back(iv);
        assert(t.queryPoint(p) == want);  // ascending by (lo, hi)
        if (it % 3 == 0 && !live.empty()) {
            size_t k = rng() % live.size();
            assert(t.erase(live[k].lo, live[k].hi));
            live.erase(live.begin() + k);
        }
    }
    for (auto iv : live) assert(t.erase(iv.lo, iv.hi));
    assert(t.empty() && t.queryPoint(7).empty());
    return 0;
}
