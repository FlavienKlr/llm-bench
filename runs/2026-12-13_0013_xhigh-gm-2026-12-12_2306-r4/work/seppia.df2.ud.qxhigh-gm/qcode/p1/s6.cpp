// Interval tree = binary search tree keyed on (lo, hi), augmented with maxHi.
// Intervals are closed: [lo, hi]. A point p is covered iff lo <= p <= hi, so
// two intervals that merely touch at an endpoint both answer a query at it.
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <random>
#include <tuple>
#include <vector>

struct Interval { long long lo = 0, hi = 0; };

inline bool operator==(const Interval& a, const Interval& b) { return a.lo == b.lo && a.hi == b.hi; }
inline bool operator<(const Interval& a, const Interval& b) { return std::tie(a.lo, a.hi) < std::tie(b.lo, b.hi); }

class IntervalTree {
public:
    IntervalTree() : root_(nullptr), size_(0) {}
    ~IntervalTree() { clear(); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    bool empty() const { return size_ == 0; }
    std::size_t size() const { return size_; }

    void insert(long long lo, long long hi) {          // duplicates are kept
        assert(lo <= hi);
        insert(root_, lo, hi);
        ++size_;
    }

    bool erase(long long lo, long long hi) {           // drops one copy of [lo,hi]
        if (!erase(root_, lo, hi)) return false;
        --size_;
        return true;
    }

    void clear() { destroy(root_); root_ = nullptr; size_ = 0; }

    std::vector<Interval> query(long long p) const {   // every interval covering p
        std::vector<Interval> out;
        collect(root_, p, out);
        std::sort(out.begin(), out.end());
        return out;
    }

private:
    struct Node {
        long long lo, hi, maxHi;
        Node *left, *right;
        Node(long long l, long long h) : lo(l), hi(h), maxHi(h), left(nullptr), right(nullptr) {}
    };

    Node *root_;
    std::size_t size_;

    static long long mx(const Node* n) { return n ? n->maxHi : INT64_MIN; }
    static void pull(Node* n) { n->maxHi = std::max(n->hi, std::max(mx(n->left), mx(n->right))); }
    static int cmp(long long lo, long long hi, const Node& n) {
        if (lo != n.lo) return lo < n.lo ? -1 : 1;
        if (hi != n.hi) return hi < n.hi ? -1 : 1;
        return 0;
    }
    static void insert(Node*& n, long long lo, long long hi) {
        if (!n) { n = new Node(lo, hi); return; }
        if (cmp(lo, hi, *n) < 0) insert(n->left, lo, hi); else insert(n->right, lo, hi);
        pull(n);
    }
    static bool erase(Node*& n, long long lo, long long hi) {
        if (!n) return false;
        int c = cmp(lo, hi, *n);
        if (c < 0) { bool d = erase(n->left, lo, hi);  pull(n); return d; }
        if (c > 0) { bool d = erase(n->right, lo, hi); pull(n); return d; }
        if (!n->left)       { Node* dead = n; n = n->right; delete dead; }
        else if (!n->right) { Node* dead = n; n = n->left;  delete dead; }
        else {                                  // move the in-order successor into n
            Node* s = n->right;
            while (s->left) s = s->left;
            n->lo = s->lo; n->hi = s->hi;
            erase(n->right, s->lo, s->hi);      // always succeeds
        }
        if (n) pull(n);                         // refresh augmentation on the way up
        return true;
    }
    static void collect(const Node* n, long long p, std::vector<Interval>& out) {
        if (!n || n->maxHi < p) return;                          // subtree ends before p
        if (p < n->lo) { collect(n->left, p, out); return; }     // right side starts later
        collect(n->left, p, out);
        if (p <= n->hi) out.push_back(Interval{n->lo, n->hi});
        collect(n->right, p, out);
    }
    static void destroy(Node* n) {
        if (!n) return;
        destroy(n->left); destroy(n->right); delete n;
    }
};

static bool same(const std::vector<Interval>& a, const std::vector<Interval>& b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) if (!(a[i] == b[i])) return false;
    return true;
}

static void check(const IntervalTree& t, long long p, std::vector<Interval> want) {
    std::sort(want.begin(), want.end());
    std::vector<Interval> got = t.query(p);
    assert(same(got, want));   // both sorted by (lo, hi)
}

int main() {
    IntervalTree t;                                  // ---- empty tree ----
    assert(t.empty() && t.size() == 0);
    check(t, -50, {}); check(t, 0, {}); check(t, 50, {});
    assert(!t.erase(1, 5));

    t.insert(1, 5); t.insert(5, 9); t.insert(2, 3); t.insert(7, 7); t.insert(10, 12);
    assert(t.size() == 5 && !t.empty());
    check(t, 0, {});                      // before everything
    check(t, 1, {{1, 5}});                // on a left endpoint
    check(t, 2, {{1, 5}, {2, 3}});        // overlapping / nested
    check(t, 5, {{1, 5}, {5, 9}});        // shared endpoint: both match
    check(t, 6, {{5, 9}});                // plain gap
    check(t, 7, {{5, 9}, {7, 7}});        // degenerate interval
    check(t, 9, {{5, 9}});                // on a right endpoint
    check(t, 13, {});                     // after everything

    assert(t.erase(2, 3));                 // ---- erase ----
    assert(!t.erase(2, 3) && t.size() == 4);
    check(t, 2, {{1, 5}});
    check(t, 3, {{1, 5}});
    assert(t.erase(1, 5) && t.erase(7, 7) && t.erase(5, 9) && t.size() == 1);
    check(t, 5, {}); check(t, 9, {}); check(t, 11, {{10, 12}});
    assert(!t.erase(99, 99));
    t.erase(10, 12);
    assert(t.empty() && t.query(11).empty());

    for (int i = 0; i < 3; ++i) t.insert(4, 8);       // ---- duplicates ----
    assert(t.size() == 3 && t.query(6).size() == 3);
    assert(t.erase(4, 8) && t.size() == 2 && t.query(6).size() == 2);
    t.clear();
    assert(t.empty() && t.size() == 0 && t.query(6).empty());

    std::mt19937 rng(20240607u);            // ---- randomized cross-check ----
    std::vector<Interval> ref;
    for (int round = 0; round < 500; ++round) {
        if (ref.empty() || (rng() % 3) != 0) {
            long long lo = static_cast<long long>(rng() % 61) - 20;
            long long hi = lo + static_cast<long long>(rng() % 26);
            t.insert(lo, hi);
            ref.push_back(Interval{lo, hi});
        } else {
            std::size_t k = rng() % ref.size();
            bool ok = t.erase(ref[k].lo, ref[k].hi);
            assert(ok);
            ref.erase(ref.begin() + static_cast<std::ptrdiff_t>(k));
        }
        assert(t.size() == ref.size());
        if (round % 29 == 0) {
            long long p = static_cast<long long>(rng() % 91) - 30;
            std::vector<Interval> brute;
            for (const Interval& in : ref) if (in.lo <= p && p <= in.hi) brute.push_back(in);
            check(t, p, brute);
        }
    }
    std::cout << "all tests passed\n";
    return 0;
}
