#include <algorithm>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <random>
#include <tuple>
#include <vector>

struct Interval {
    int l = 0, r = 0;  // valid when l <= r; overlap of a point p means l <= p <= r (endpoints touch)
};
inline bool operator==(const Interval& a, const Interval& b) { return a.l == b.l && a.r == b.r; }
inline bool operator!=(const Interval& a, const Interval& b) { return !(a == b); }
inline bool operator<(const Interval& a, const Interval& b) { return std::tie(a.l, a.r) < std::tie(b.l, b.r); }

static std::mt19937& rnd() { static std::mt19937 e(0x9E3779B9u); return e; }

// Randomized balanced BST (treap) keyed by (l, r), augmented per subtree with
// minL = smallest left endpoint and maxR = largest right endpoint.
namespace it {

struct Node {
    Interval iv;
    int minL, maxR;
    uint32_t pri;
    Node *l = nullptr, *r = nullptr;
    explicit Node(const Interval& i) : iv(i), minL(i.l), maxR(i.r), pri(rnd()) {}
};

inline void pull(Node* n) {
    n->minL = n->iv.l;
    n->maxR = n->iv.r;
    if (n->l) { n->minL = std::min(n->minL, n->l->minL); n->maxR = std::max(n->maxR, n->l->maxR); }
    if (n->r) { n->minL = std::min(n->minL, n->r->minL); n->maxR = std::max(n->maxR, n->r->maxR); }
}

Node* merge(Node* a, Node* b) {  // requires every key in a <= every key in b
    if (!a) return b;
    if (!b) return a;
    if (a->pri > b->pri) { a->r = merge(a->r, b); pull(a); return a; }
    b->l = merge(a, b->l); pull(b); return b;
}

void split(Node* t, const Interval& k, Node*& lo, Node*& hi) {  // lo: keys <= k, hi: keys > k
    if (!t) { lo = hi = nullptr; return; }
    if (!(k < t->iv)) { lo = t; split(t->r, k, lo->r, hi); pull(lo); }
    else              { hi = t; split(t->l, k, lo, hi->l); pull(hi); }
}

bool erase(Node*& t, const Interval& k) {  // removes one occurrence
    if (!t) return false;
    if (t->iv < k) return erase(t->r, k);
    if (k < t->iv) return erase(t->l, k);
    Node* dead = t;
    t = merge(t->l, t->r);
    delete dead;
    return true;
}

void collect(Node* t, int p, std::vector<Interval>& out) {
    if (!t || t->minL > p || t->maxR < p) return;  // subtree cannot cover p
    collect(t->l, p, out);
    if (t->iv.l <= p && p <= t->iv.r) out.push_back(t->iv);
    collect(t->r, p, out);
}

void destroy(Node* t) { if (t) { destroy(t->l); destroy(t->r); delete t; } }

}  // namespace it

class IntervalTree {
public:
    IntervalTree() = default;
    ~IntervalTree() { it::destroy(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(Interval iv) {
        assert(iv.l <= iv.r);
        it::Node *lo = nullptr, *hi = nullptr;
        it::split(root_, iv, lo, hi);
        root_ = it::merge(it::merge(lo, new it::Node(iv)), hi);
        ++size_;
    }
    bool erase(Interval iv) {
        if (!it::erase(root_, iv)) return false;
        --size_;
        return true;
    }
    std::vector<Interval> query(int p) const {  // all intervals covering p, sorted by (l, r)
        std::vector<Interval> out;
        it::collect(root_, p, out);
        return out;
    }
    int size() const { return size_; }
    bool empty() const { return size_ == 0; }

private:
    it::Node* root_ = nullptr;
    int size_ = 0;
};

int main() {
    // --- empty tree ---
    {
        IntervalTree t;
        assert(t.empty() && t.size() == 0);
        assert(t.query(0).empty() && t.query(-100000).empty() && t.query(100000).empty());
        assert(!t.erase(Interval{2, 5}));
        assert(t.empty() && t.size() == 0);
    }

    // --- overlaps, gaps, touching endpoints ---
    {
        IntervalTree t;
        for (Interval iv : std::vector<Interval>{{1, 3}, {2, 6}, {8, 9}, {-5, -1}, {3, 3}})
            t.insert(iv);
        assert(t.size() == 5);
        assert(t.query(-6).empty());
        assert(t.query(-1) == std::vector<Interval>{{-5, -1}});   // right endpoint touched
        assert(t.query(0).empty());                               // gap between -1 and 1
        assert(t.query(1) == std::vector<Interval>{{1, 3}});
        assert(t.query(2) == std::vector<Interval>{{1, 3}, {2, 6}});
        assert(t.query(3) == std::vector<Interval>{{1, 3}, {2, 6}, {3, 3}});
        assert(t.query(6) == std::vector<Interval>{{2, 6}});      // right endpoint touched
        assert(t.query(7).empty());                               // gap
        assert(t.query(9) == std::vector<Interval>{{8, 9}});
        assert(t.query(10).empty());
    }

    // --- erase (including duplicate values and draining the tree) ---
    {
        IntervalTree t;
        t.insert(Interval{2, 2});
        t.insert(Interval{2, 2});
        t.insert(Interval{1, 4});
        assert(t.size() == 3);
        assert(t.query(2) == std::vector<Interval>{{1, 4}, {2, 2}, {2, 2}});
        assert(t.erase(Interval{2, 3}));   // not present
        assert(t.size() == 3);
        assert(t.erase(Interval{2, 2}));
        assert(t.size() == 2);
        assert(t.query(2) == std::vector<Interval>{{1, 4}, {2, 2}});
        assert(t.erase(Interval{1, 4}));
        assert(t.erase(Interval{2, 2}));
        assert(t.erase(Interval{2, 2}));   // already gone
        assert(t.empty() && t.query(2).empty());
    }

    // --- randomized stress test against brute force ---
    {
        std::mt19937 g(7);
        std::vector<Interval> v;
        IntervalTree t;
        for (int iter = 0; iter < 20000; ++iter) {
            if (v.empty() || g() % 3 != 0) {
                int a = (int)(g() % 50) - 10, b = (int)(g() % 50) - 10;
                Interval iv{std::min(a, b), std::max(a, b)};
                v.push_back(iv);
                t.insert(iv);
            } else {
                size_t i = g() % v.size();
                assert(t.erase(v[i]));
                v.erase(v.begin() + (long)i);
            }
            assert(t.size() == (int)v.size());
            int p = (int)(g() % 60) - 15;
            std::vector<Interval> want;
            for (const Interval& iv : v)
                if (iv.l <= p && p <= iv.r) want.push_back(iv);
            std::sort(want.begin(), want.end());
            assert(t.query(p) == want);
        }
    }

    std::cout << "All tests passed\n";
    return 0;
}
